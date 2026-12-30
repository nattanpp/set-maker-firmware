#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# tools/release.sh against a bare repository on disk and a small web server that stands in for GitHub's release page and the CDN: the
# checks that stop it before anything is pushed, the one question, the push, the wait for the package, the hash check, the RAM line, the
# CDN files and the install (a stand-in that records what it was given). No network, no hardware.   sh tests/release_sh_test.sh
set -u
root=$(cd "$(dirname "$0")/.." && pwd)
work=$(mktemp -d "${TMPDIR:-/tmp}/fm1-rel-test.XXXXXX")
pid=
cleanup() { [ -n "$pid" ] && kill "$pid" 2>/dev/null; rm -rf "$work"; }
trap cleanup EXIT INT TERM
fail=0
ok() { if [ "$1" = 0 ]; then echo "ok    $2"; else echo "FAIL  $2"; fail=$((fail + 1)); fi; }
export GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@example.invalid GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@example.invalid
export FM1_POLL_SECS=1

port=8771
mkdir -p "$work/srv/cdn"
python3 -m http.server "$port" --bind 127.0.0.1 --directory "$work/srv" >/dev/null 2>&1 &
pid=$!
i=0; while [ $i -lt 40 ]; do curl -fs -o /dev/null "http://127.0.0.1:$port/" && break; i=$((i + 1)); sleep 0.25; done
export FM1_RELEASE_BASE="http://127.0.0.1:$port" FM1_CDN_BASE="http://127.0.0.1:$port/cdn"

cat > "$work/install-stub.sh" <<'EOF'
#!/bin/sh
echo "$@" > "$STUB_LOG"
exit "${STUB_EXIT:-0}"
EOF
export FM1_INSTALL_SH="$work/install-stub.sh" STUB_LOG="$work/install.log"

# a repository with a finished version: one commit on main, the changelog entry and the version in the source
mk() {
    d=$work/$1
    git init -q --bare "$d.git"
    git init -q "$d"
    mkdir -p "$d/tools" "$d/firmware/src"
    cp "$root/tools/release.sh" "$d/tools/"
    printf '# Changelog\n\n## 1.2.3 (today)\n\n- a thing\n' > "$d/CHANGELOG.md"
    printf '#define SM_VERSION "1.2.3"\n' > "$d/firmware/src/setui.h"
    git -C "$d" checkout -q -b main
    git -C "$d" add -A
    git -C "$d" commit -q -m "Set-maker 1.2.3"
    git -C "$d" remote add origin "$d.git"
}
pushed_main() { git --git-dir="$1.git" rev-parse -q --verify refs/heads/main >/dev/null 2>&1; }
pushed_tag() { git --git-dir="$1.git" rev-parse -q --verify refs/tags/v1.2.3 >/dev/null 2>&1; }
# what GitHub would have: the package, its sums, the report and the two CDN files (after $2 seconds, so the wait is real)
publish() {
    rel=$work/srv/releases/download/v1.2.3
    ( sleep "$2"; mkdir -p "$rel"; printf 'firmware bytes of the package\n' > "$rel/dinghy-1.2.3.fwsc"
      h=$(sha256sum "$rel/dinghy-1.2.3.fwsc" | cut -d' ' -f1); [ "$1" = bad ] && h=0000000000000000000000000000000000000000000000000000000000000000
      printf '%s  dinghy-1.2.3.fwsc\n' "$h" > "$rel/SHA256SUMS"
      printf 'Image: 580000 bytes\nRAM free: 392 bytes\n' > "$rel/BUILD-REPORT.txt"
      printf 'x\n' > "$work/srv/cdn/fm1emu-1.2.3.js"; printf 'x\n' > "$work/srv/cdn/fm1install-1.2.3.js" ) &
}
unpublish() { rm -rf "$work/srv/releases" "$work/srv/cdn/"*.js; }
run() { d=$1; shift; ( cd "$work/$d" && "$@" ); }

sh "$root/tools/release.sh" >/dev/null 2>&1; [ $? = 2 ]; ok $? "no version: usage, exit 2"
sh "$root/tools/release.sh" 3.10.0 >/dev/null 2>&1; [ $? = 2 ]; ok $? "a version with a two digit part (3.10.0) is refused: the build takes one digit for each part"
sh "$root/tools/release.sh" 4.0 >/dev/null 2>&1; [ $? = 2 ]; ok $? "a version of two parts is refused"
mk r0
out=$(run r0 sh tools/release.sh 1.2.3 --what 2>&1); st=$?
[ "$st" = 2 ] && echo "$out" | grep -q "unknown option"; ok $? "an option it does not know: exit 2"

mk r1; git -C "$work/r1" checkout -q -b other
out=$(echo y | run r1 sh tools/release.sh 1.2.3 2>&1); st=$?
[ "$st" = 1 ] && echo "$out" | grep -q "not main" && ! pushed_tag "$work/r1"; ok $? "not on main: stopped, nothing pushed"

mk r2; echo more >> "$work/r2/CHANGELOG.md"
out=$(echo y | run r2 sh tools/release.sh 1.2.3 2>&1); st=$?
[ "$st" = 1 ] && echo "$out" | grep -q "not committed" && ! pushed_main "$work/r2"; ok $? "changes not committed: stopped, nothing pushed"

mk r3
out=$(echo y | run r3 sh tools/release.sh 1.2.4 2>&1); st=$?
[ "$st" = 1 ] && echo "$out" | grep -q "no entry for 1.2.4" && ! pushed_main "$work/r3"; ok $? "no changelog entry: stopped"

mk r4; sed -i.bak 's/1\.2\.3/1.2.2/' "$work/r4/firmware/src/setui.h"; rm -f "$work/r4/firmware/src/setui.h.bak"; git -C "$work/r4" commit -q -am version
out=$(echo y | run r4 sh tools/release.sh 1.2.3 2>&1); st=$?
[ "$st" = 1 ] && echo "$out" | grep -q "SM_VERSION" && ! pushed_main "$work/r4"; ok $? "SM_VERSION is another version: stopped"

mk r5; git -C "$work/r5" tag -a v1.2.3 -m old; echo x > "$work/r5/more.txt"; git -C "$work/r5" add -A; git -C "$work/r5" commit -q -m next
out=$(echo y | run r5 sh tools/release.sh 1.2.3 2>&1); st=$?
[ "$st" = 1 ] && echo "$out" | grep -q "is not this commit" && ! pushed_main "$work/r5"; ok $? "the tag is on another commit: stopped"

mk r6
out=$(echo n | run r6 sh tools/release.sh 1.2.3 2>&1); st=$?
[ "$st" = 1 ] && echo "$out" | grep -q "Nothing was pushed" && ! pushed_main "$work/r6" && ! pushed_tag "$work/r6" && [ -z "$(git -C "$work/r6" tag)" ]; ok $? "the question answered no: nothing pushed, no tag made"

# the whole way, with the install
mk r7; unpublish; publish good 3
start=$(date +%s)
out=$(echo y | run r7 sh tools/release.sh 1.2.3 2>&1); st=$?
took=$(($(date +%s) - start))
[ "$st" = 0 ]; ok $? "the whole way: exit 0 (got $st)"
pushed_main "$work/r7" && pushed_tag "$work/r7" && [ "$(git --git-dir="$work/r7.git" rev-parse 'v1.2.3^{commit}')" = "$(git -C "$work/r7" rev-parse HEAD)" ]; ok $? "main and the tag are on origin, the tag on this commit (made by the script)"
[ "$took" -ge 3 ]; ok $? "it waited for the package ($took s)"
echo "$out" | grep -q "Hash checked" && [ -f "$work/r7/build/release-1.2.3/dinghy-1.2.3.fwsc" ]; ok $? "the package is downloaded and its hash checked"
echo "$out" | grep -q "RAM free: 392 bytes"; ok $? "the RAM that is free is printed"
echo "$out" | grep -q "On the CDN: fm1emu-1.2.3.js" && echo "$out" | grep -q "On the CDN: fm1install-1.2.3.js"; ok $? "the emulator and installer files are found on the CDN"
[ "$(cat "$work/install.log")" = "$work/r7/build/release-1.2.3/dinghy-1.2.3.fwsc" ] || [ "$(cat "$work/install.log")" = "build/release-1.2.3/dinghy-1.2.3.fwsc" ]; ok $? "the installer got the package and no --yes ($(cat "$work/install.log"))"
echo "$out" | grep -q "Done: the FM-1 runs 1.2.3"; ok $? "and it says it is done"

# --yes asks nothing and passes --yes on; a tag that is already there on this commit is used
mk r8; git -C "$work/r8" tag -a v1.2.3 -m mine; unpublish; publish good 0; rm -f "$STUB_LOG"
out=$(run r8 sh tools/release.sh 1.2.3 --yes </dev/null 2>&1); st=$?
[ "$st" = 0 ] && grep -q -- "--yes" "$STUB_LOG" && ! echo "$out" | grep -q "made now"; ok $? "--yes: no question, the installer is told --yes, an existing tag is used"

# --no-install
mk r9; unpublish; publish good 0; rm -f "$STUB_LOG"
out=$(run r9 sh tools/release.sh 1.2.3 --yes --no-install </dev/null 2>&1); st=$?
[ "$st" = 0 ] && [ ! -e "$STUB_LOG" ] && echo "$out" | grep -q "Not installed"; ok $? "--no-install: the package is fetched and the installer is not started"

# a package that does not match its hash is never installed
mk r10; unpublish; publish bad 0; rm -f "$STUB_LOG"
out=$(run r10 sh tools/release.sh 1.2.3 --yes </dev/null 2>&1); st=$?
[ "$st" = 1 ] && echo "$out" | grep -q "It was not installed" && [ ! -e "$STUB_LOG" ]; ok $? "a wrong hash: stopped, the installer is not started"

# the build never comes
mk r11; unpublish; rm -f "$STUB_LOG"
out=$(FM1_POLL_MAX=3 run r11 sh tools/release.sh 1.2.3 --yes </dev/null 2>&1); st=$?
[ "$st" = 1 ] && echo "$out" | grep -q "Actions page" && pushed_tag "$work/r11" && [ ! -e "$STUB_LOG" ]; ok $? "no package in time: stopped, says where to look, and it is already pushed"

# the installer fails: its code is reported
mk r12; unpublish; publish good 0
out=$(STUB_EXIT=6 run r12 sh tools/release.sh 1.2.3 --yes </dev/null 2>&1); st=$?
[ "$st" = 1 ] && echo "$out" | grep -q "ended with code 6"; ok $? "the install fails: code 6 reported, the package kept, exit 1"

# only the emulator files are late: it says so and goes on
mk r13; unpublish; publish good 0; sleep 1; rm -f "$work/srv/cdn/fm1install-1.2.3.js"
out=$(FM1_POLL_SECS=0 run r13 sh tools/release.sh 1.2.3 --yes --no-install </dev/null 2>&1); st=$?
[ "$st" = 0 ] && echo "$out" | grep -q "Not on the CDN yet: fm1install-1.2.3.js" && echo "$out" | grep -q "On the CDN: fm1emu-1.2.3.js"; ok $? "a file not on the CDN yet is said, and it goes on"

grep -q "$(printf '\342\200[\224\223]')" "$root/tools/release.sh"; [ $? -ne 0 ]; ok $? "no long dash in the script"

if [ "$fail" = 0 ]; then echo "release_sh tests passed"; else echo "RELEASE_SH TESTS FAILED ($fail)"; fi
exit "$fail"
