#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# tools/fm1_install.sh with a stand-in installer and stand-in mido and rtmidi: the environment is used as it is, the arguments and the
# exit code go through, a package at an address is downloaded to a file and removed again, and a missing Python or a failed
# download is said plainly. No network, no hardware.   sh tests/install_sh_test.sh
set -u
root=$(cd "$(dirname "$0")/.." && pwd)
work=$(mktemp -d "${TMPDIR:-/tmp}/fm1-sh-test.XXXXXX")
pid=
cleanup() { [ -n "$pid" ] && kill "$pid" 2>/dev/null; rm -rf "$work"; }
trap cleanup EXIT INT TERM
fail=0
ok() { if [ "$1" = 0 ]; then echo "ok    $2"; else echo "FAIL  $2"; fail=$((fail + 1)); fi; }

mkdir -p "$work/tools" "$work/srv" "$work/tmp"
cp "$root/tools/fm1_install.sh" "$work/tools/"
cat > "$work/tools/fm1_install.py" <<'EOF'
import os, sys
a = sys.argv[1:]
size = os.path.getsize(a[0]) if a and os.path.exists(a[0]) else -1
print("ARGS %s SIZE %d" % (" ".join(os.path.basename(x) if os.path.isabs(x) else x for x in a), size))
sys.exit(int(os.environ.get("STUB_EXIT", "0")))
EOF
printf 'package bytes\n' > "$work/srv/dinghy-9.9.9.fwsc"

export FM1_INSTALLER_HOME="$work/home" HOME="$work/h" TMPDIR="$work/tmp"
mkdir -p "$HOME"
python3 -m venv "$FM1_INSTALLER_HOME" || { echo "FAIL  venv"; exit 1; }
sp=$(ls -d "$FM1_INSTALLER_HOME"/lib/python*/site-packages)
mkdir -p "$sp/mido" "$sp/rtmidi"; : > "$sp/mido/__init__.py"; : > "$sp/rtmidi/__init__.py"

out=$(sh "$work/tools/fm1_install.sh" a.fwsc --yes 2>&1); st=$?
[ "$st" = 0 ] && [ "$out" = "ARGS a.fwsc --yes SIZE -1" ]; ok $? "arguments go through to the installer, nothing is set up again"
out=$(STUB_EXIT=6 sh "$work/tools/fm1_install.sh" --info 2>&1); st=$?
[ "$st" = 6 ] && [ "$out" = "ARGS --info SIZE -1" ]; ok $? "the installer's exit code is the script's exit code"

python3 -m http.server 8766 --bind 127.0.0.1 --directory "$work/srv" >/dev/null 2>&1 &
pid=$!
i=0; while [ $i -lt 40 ]; do curl -fs -o /dev/null http://127.0.0.1:8766/dinghy-9.9.9.fwsc && break; i=$((i + 1)); sleep 0.25; done
out=$(sh "$work/tools/fm1_install.sh" http://127.0.0.1:8766/dinghy-9.9.9.fwsc --yes 2>&1); st=$?
echo "$out" | grep -q "ARGS dinghy-9.9.9.fwsc --yes SIZE 14"; ok $((st + $?)) "an address: the package is downloaded to a file and handed over"
[ -z "$(ls -A "$work/tmp")" ]; ok $? "and the downloaded file is gone afterwards"
out=$(sh "$work/tools/fm1_install.sh" http://127.0.0.1:8766/missing.fwsc 2>&1); st=$?
[ "$st" = 2 ] && echo "$out" | grep -q "the download failed"; ok $? "a download that fails says so and exits 2"
[ -z "$(ls -A "$work/tmp")" ]; ok $? "and leaves nothing behind"
out=$(FM1_PYTHON=no-such-python sh "$work/tools/fm1_install.sh" --info 2>&1); st=$?
[ "$st" = 2 ] && echo "$out" | grep -q "is not installed"; ok $? "no Python: said plainly, exit 2"
out=$(FM1_INSTALLER_HOME="$work/empty" PATH="$work/none:/usr/bin:/bin" FM1_PYTHON=false sh "$work/tools/fm1_install.sh" --info 2>&1); st=$?
[ "$st" = 2 ]; ok $? "an environment that cannot be made: exit 2"
grep -q "$(printf '\342\200[\224\223]')" "$root/tools/fm1_install.sh"; [ $? -ne 0 ]; ok $? "no long dash in the script"

if [ "$fail" = 0 ]; then echo "install_sh tests passed"; else echo "INSTALL_SH TESTS FAILED ($fail)"; fi
exit "$fail"
