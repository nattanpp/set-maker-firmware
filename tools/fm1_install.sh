#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Install a Set-maker package on the FM-1 from a Mac or Linux terminal with one command and nothing set up first.
# The first run makes a small Python environment of its own (in $HOME/.fm1-installer, or $FM1_INSTALLER_HOME) and puts mido and
# python-rtmidi in it; later runs start at once. Nothing else on the computer is touched.
#
#   sh tools/fm1_install.sh dinghy-X.fwsc            install a package (asks before it writes)
#   sh tools/fm1_install.sh URL                      the same for a package at an address (it is downloaded first)
#   sh tools/fm1_install.sh --info                   read the FM-1's identity and change nothing
#   sh tools/fm1_install.sh dinghy-X.fwsc --yes      do not ask
#
# Everything after the first word goes to tools/fm1_install.py (--port, --force and the exit codes are there).
# FM1_PYTHON picks the Python that makes the environment (default python3).
set -eu

here=$(cd "$(dirname "$0")" && pwd)
home=${FM1_INSTALLER_HOME:-$HOME/.fm1-installer}
py=${FM1_PYTHON:-python3}

if ! command -v "$py" >/dev/null 2>&1; then
    echo "fm1_install: $py is not installed. On a Mac, run  xcode-select --install  once, then try again; on Linux install python3 and python3-venv." >&2
    exit 2
fi

if [ ! -x "$home/bin/python" ]; then
    echo "First run: making a small Python environment in $home (once)."
    if ! "$py" -m venv "$home"; then
        echo "fm1_install: could not make the environment. On Debian or Ubuntu install python3-venv, then try again." >&2
        exit 2
    fi
fi

if ! "$home/bin/python" -c "import mido, rtmidi" >/dev/null 2>&1; then
    echo "Installing mido and python-rtmidi (once, a few seconds)."
    if ! "$home/bin/python" -m pip install --quiet --disable-pip-version-check mido python-rtmidi; then
        echo "fm1_install: pip could not install mido and python-rtmidi. Check the network, then try again. On Linux the ALSA headers may be needed (libasound2-dev)." >&2
        exit 2
    fi
fi

# a package at an address is downloaded to a file of its own first and checked by the installer like any other
tmp=
case "${1:-}" in
    http://*|https://*)
        url=$1; shift
        tmp=$(mktemp -d "${TMPDIR:-/tmp}/fm1-install.XXXXXX")
        trap 'rm -rf "$tmp"' EXIT INT TERM
        name=${url##*/}
        case "$name" in *.fwsc) ;; *) name=package.fwsc ;; esac
        echo "Downloading $name"
        if ! curl -fL --silent --show-error -o "$tmp/$name" "$url"; then
            echo "fm1_install: the download failed ($url)." >&2
            exit 2
        fi
        set -- "$tmp/$name" "$@"
        ;;
esac

# (not exec: the downloaded file is removed when the installer ends)
status=0
"$home/bin/python" "$here/fm1_install.py" "$@" || status=$?
exit "$status"
