#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# tools/publish_branch.sh against a bare repository on disk: a branch that does not exist is made, a second publish adds to it, the
# same bytes again are no change, and several publishes at once (two jobs of one release, and more) all keep their files.
#   sh tests/publish_branch_test.sh
set -u
root=$(cd "$(dirname "$0")/.." && pwd)
work=$(mktemp -d "${TMPDIR:-/tmp}/fm1-pub-test.XXXXXX")
trap 'rm -rf "$work"' EXIT INT TERM
fail=0
ok() { if [ "$1" = 0 ]; then echo "ok    $2"; else echo "FAIL  $2"; fail=$((fail + 1)); fi; }
export GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@example.invalid GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@example.invalid

git init -q --bare "$work/origin.git"
git init -q "$work/src"
cd "$work/src" || exit 1
git checkout -q -b main
echo hello > README
git add README
git commit -q -m first
git remote add origin "$work/origin.git"
git push -q origin main
mkdir "$work/src/build"
printf 'module one\n' > build/fm1install-1.js
printf 'package one\n' > build/dinghy-1.fwsc

sh "$root/tools/publish_branch.sh" emulator "Installer 1" build/fm1install-1.js build/dinghy-1.fwsc >/dev/null 2>&1
ok $? "a branch that does not exist is made"
files=$(git --git-dir="$work/origin.git" ls-tree --name-only emulator | tr '\n' ' ')
[ "$files" = "dinghy-1.fwsc fm1install-1.js " ]; ok $? "it holds the two files and nothing of main (got: $files)"
[ "$(git --git-dir="$work/origin.git" rev-parse main)" = "$(git rev-parse main)" ]; ok $? "main is untouched"
[ "$(git status --porcelain | grep -v build/ | wc -l)" -eq 0 ] && [ "$(git branch --show-current)" = main ]; ok $? "and the checkout it ran in is as it was"

sh "$root/tools/publish_branch.sh" >/dev/null 2>&1; [ $? = 2 ]; ok $? "no arguments: usage, exit 2"
out=$(sh "$root/tools/publish_branch.sh" emulator "x" build/missing.js 2>&1); [ $? = 2 ]; ok $? "a file that is not there: exit 2"

before=$(git --git-dir="$work/origin.git" rev-parse emulator)
out=$(sh "$root/tools/publish_branch.sh" emulator "again" build/fm1install-1.js 2>&1)
[ "$(git --git-dir="$work/origin.git" rev-parse emulator)" = "$before" ] && echo "$out" | grep -q "nothing new"; ok $? "the same bytes again: no new commit"

printf 'module one, changed\n' > build/fm1install-1.js
sh "$root/tools/publish_branch.sh" emulator "changed" build/fm1install-1.js >/dev/null 2>&1
[ "$(git --git-dir="$work/origin.git" show emulator:fm1install-1.js)" = "module one, changed" ]; ok $? "a file with other bytes is replaced"

# a push that is refused once (a hook of the bare repository refuses the first one, as a push that lost the race would be) is tried again
printf '#!/bin/sh\nif [ ! -e "%s/refused-once" ]; then : > "%s/refused-once"; echo "refused for the test" >&2; exit 1; fi\nexit 0\n' "$work" "$work" > "$work/origin.git/hooks/pre-receive"
chmod +x "$work/origin.git/hooks/pre-receive"
printf 'late\n' > build/late.js
out=$(sh "$root/tools/publish_branch.sh" emulator "late" build/late.js 2>&1); rc=$?
rm -f "$work/origin.git/hooks/pre-receive"
[ "$rc" = 0 ] && echo "$out" | grep -q "trying again" && git --git-dir="$work/origin.git" cat-file -e emulator:late.js 2>/dev/null; ok $? "a push that is refused once is tried again and gets through"

# six publishes at the same moment, each from a clone of its own (as two jobs on two machines are), each with its own files: none may be lost
i=1
while [ $i -le 6 ]; do
    git clone -q "$work/origin.git" "$work/c$i" 2>/dev/null
    git -C "$work/c$i" checkout -q main
    mkdir "$work/c$i/build"
    printf 'module %s\n' "$i" > "$work/c$i/build/m$i.js"
    printf 'package %s\n' "$i" > "$work/c$i/build/p$i.fwsc"
    i=$((i + 1))
done
i=1
while [ $i -le 6 ]; do
    ( cd "$work/c$i" && FM1_PUBLISH_TRIES=30 sh "$root/tools/publish_branch.sh" emulator "Installer $i" "build/m$i.js" "build/p$i.fwsc" >/dev/null 2>&1; echo $? > "$work/rc$i" ) &
    i=$((i + 1))
done
wait
bad=0
i=1
while [ $i -le 6 ]; do
    [ "$(cat "$work/rc$i")" = 0 ] || bad=$((bad + 1))
    git --git-dir="$work/origin.git" cat-file -e "emulator:m$i.js" 2>/dev/null || bad=$((bad + 1))
    git --git-dir="$work/origin.git" cat-file -e "emulator:p$i.fwsc" 2>/dev/null || bad=$((bad + 1))
    i=$((i + 1))
done
[ "$bad" = 0 ]; ok $? "six at once: every one succeeded and every file is on the branch ($bad missing)"
git --git-dir="$work/origin.git" cat-file -e emulator:dinghy-1.fwsc 2>/dev/null; ok $? "and the earlier files are still there"
[ "$(git --git-dir="$work/origin.git" log --oneline emulator | wc -l)" -ge 8 ] && [ "$(git --git-dir="$work/origin.git" rev-list --max-parents=0 emulator | wc -l)" = 1 ]; ok $? "one history, no second root"
[ -z "$(git worktree list | grep -v "$work/src ")" ]; ok $? "no worktree is left behind"
grep -q "$(printf '\342\200[\224\223]')" "$root/tools/publish_branch.sh"; [ $? -ne 0 ]; ok $? "no long dash in the script"

if [ "$fail" = 0 ]; then echo "publish_branch tests passed"; else echo "PUBLISH_BRANCH TESTS FAILED ($fail)"; fi
exit "$fail"
