#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# One command from a finished version to the FM-1: check, push, wait for GitHub's build, download and verify the package, install it.
#
#   sh tools/release.sh 4.0.0                 asks once, then does everything
#   sh tools/release.sh 4.0.0 --yes           does not ask (the installer still asks before it writes to the FM-1, unless it is given --yes too)
#   sh tools/release.sh 4.0.0 --no-install    everything but the install (the package is left in build/release-4.0.0)
#
# It stops, and changes nothing, when: the branch is not main, the tree has changes, CHANGELOG.md has no entry for the version, SM_VERSION in
# firmware/src/setui.h is another one, or the tag vX.Y.Z already exists and is not this commit. If the tag is not there it is made.
# Then: push main and the tag; wait for the package at the release (about three minutes; every 30 s, up to 25 minutes); download it and
# SHA256SUMS; check the hash; print the RAM that is free (BUILD-REPORT.txt); look for the emulator and installer files on the CDN; install.
#
# For a test or another fork: FM1_RELEASE_BASE (default https://github.com/OWNER/REPO from origin), FM1_CDN_BASE (default
# https://cdn.jsdelivr.net/gh/OWNER/REPO@emulator), FM1_POLL_SECS (30), FM1_POLL_MAX (50), FM1_INSTALL_SH (default tools/fm1_install.sh).
# Exit codes: 0 done, 1 stopped (a check failed, the build did not come, the hash is wrong, the install failed or was cancelled), 2 bad use.
set -eu

here=$(cd "$(dirname "$0")" && pwd)
cd "$here/.."

ver=${1:-}
case "$ver" in
    [0-9].[0-9].[0-9]) shift ;;
    *) echo "usage: sh tools/release.sh X.Y.Z [--yes] [--no-install]  (one digit each: the build takes one digit for each part of the version)" >&2; exit 2 ;;
esac
yes=0; install=1
for a in "$@"; do
    case "$a" in
        --yes) yes=1 ;;
        --no-install) install=0 ;;
        *) echo "release: unknown option $a" >&2; exit 2 ;;
    esac
done
tag=v$ver
poll_secs=${FM1_POLL_SECS:-30}
poll_max=${FM1_POLL_MAX:-50}

say() { printf '%s\n' "$*"; }
stop() { printf 'release: %s\n' "$*" >&2; exit 1; }

# ---------------------------------------------------------------- checks (nothing is changed before they all pass)
[ "$(git rev-parse --abbrev-ref HEAD)" = main ] || stop "this is branch $(git rev-parse --abbrev-ref HEAD), not main."
[ -z "$(git status --porcelain)" ] || stop "the tree has changes that are not committed. Nothing was pushed."
grep -q "^## $ver\([^0-9.]\|\$\)" CHANGELOG.md || stop "CHANGELOG.md has no entry for $ver."
grep -q "#define SM_VERSION *\"$ver\"" firmware/src/setui.h || stop "SM_VERSION in firmware/src/setui.h is not $ver."
head=$(git rev-parse HEAD)
if git rev-parse -q --verify "refs/tags/$tag" >/dev/null; then
    [ "$(git rev-parse "$tag^{commit}")" = "$head" ] || stop "the tag $tag exists and is not this commit."
    made_tag=0
else
    made_tag=1
fi

if [ -n "${FM1_RELEASE_BASE:-}" ]; then
    base=$FM1_RELEASE_BASE
else
    slug=$(git remote get-url origin | sed -E 's#^(https?://|ssh://)?(git@)?github\.com[:/]##; s#\.git$##')
    case "$slug" in */*) ;; *) stop "origin ($slug) is not a GitHub repository; set FM1_RELEASE_BASE." ;; esac
    base=https://github.com/$slug
fi
if [ -n "${FM1_CDN_BASE:-}" ]; then
    cdn=$FM1_CDN_BASE
else
    cdn=https://cdn.jsdelivr.net/gh/${slug:-}@emulator
    [ -n "${slug:-}" ] || cdn=
fi
pkg=dinghy-$ver.fwsc
url=$base/releases/download/$tag
out=build/release-$ver

if command -v sha256sum >/dev/null 2>&1; then sha() { sha256sum "$1" | cut -d' ' -f1; }; else sha() { shasum -a 256 "$1" | cut -d' ' -f1; }; fi

# ---------------------------------------------------------------- the one question
say "Set-maker $ver is ready: branch main at $(git rev-parse --short HEAD), tag $tag$([ "$made_tag" = 1 ] && echo ' (made now)')."
if [ "$yes" = 0 ]; then
    if [ "$install" = 1 ]; then what="push main and $tag, wait for the build (about 3 minutes), then install it on the FM-1"; else what="push main and $tag, wait for the build and download the package"; fi
    printf 'Go on: %s? [y/N] ' "$what"
    read -r ans || ans=n
    case "$ans" in y|Y|yes|YES) ;; *) say "Stopped. Nothing was pushed."; exit 1 ;; esac
fi

# ---------------------------------------------------------------- push
[ "$made_tag" = 1 ] && git tag -a "$tag" -m "Set-maker $ver"
git push origin main || stop "the push of main was refused. Nothing else was done."
git push origin "$tag" || stop "the push of $tag was refused (main is pushed)."
say "Pushed. GitHub builds the package now."

# ---------------------------------------------------------------- wait for the package
n=0
start=$(date +%s)
while :; do
    if curl -fsIL -o /dev/null "$url/$pkg"; then break; fi
    n=$((n + 1))
    [ "$n" -lt "$poll_max" ] || stop "no package at $url/$pkg after $((($(date +%s) - start) / 60)) minutes. Look at the Actions page of the repository ($base/actions): the build may have failed. Run this again when it is fixed (nothing needs to be pushed again)."
    printf '\r  waiting for the build, %ss   ' "$(($(date +%s) - start))"
    sleep "$poll_secs"
done
printf '\r%-60s\n' "The package is there ($(($(date +%s) - start)) s)."

# ---------------------------------------------------------------- download and check
mkdir -p "$out"
curl -fsSL -o "$out/$pkg" "$url/$pkg" || stop "the download of $pkg failed."
curl -fsSL -o "$out/SHA256SUMS" "$url/SHA256SUMS" || stop "the download of SHA256SUMS failed."
curl -fsSL -o "$out/BUILD-REPORT.txt" "$url/BUILD-REPORT.txt" 2>/dev/null || : > "$out/BUILD-REPORT.txt"
want=$(grep " $pkg\$" "$out/SHA256SUMS" | cut -d' ' -f1 | head -n 1)
[ -n "$want" ] || stop "SHA256SUMS has no line for $pkg."
got=$(sha "$out/$pkg")
[ "$got" = "$want" ] || stop "the hash of the download is $got, the release says $want. It was not installed."
say "Hash checked: $got"
say "Package: $out/$pkg ($(wc -c < "$out/$pkg" | tr -d ' ') bytes)"
if grep -qi "ram" "$out/BUILD-REPORT.txt"; then
    grep -i "ram" "$out/BUILD-REPORT.txt" | head -n 4 | sed 's/^/  /'
else
    say "  (BUILD-REPORT.txt has no RAM line)"
fi

# ---------------------------------------------------------------- the files a site loads (they are made by the same tag, a little later)
if [ -n "$cdn" ]; then
    for f in fm1emu-$ver.js fm1install-$ver.js; do
        k=0
        while ! curl -fsIL -o /dev/null "$cdn/$f"; do
            k=$((k + 1))
            [ "$k" -lt 6 ] || break
            sleep "$poll_secs"
        done
        if [ "$k" -lt 6 ]; then
            say "On the CDN: $f"
        else
            say "Not on the CDN yet: $f (the emulator job may still run, or the CDN keeps the branch for a while; a site that shows 'not found' can wait or ask the CDN to refresh the file)"
        fi
    done
fi

# ---------------------------------------------------------------- install
if [ "$install" = 0 ]; then
    say "Not installed (--no-install). To install: sh tools/fm1_install.sh $out/$pkg"
    exit 0
fi
inst=${FM1_INSTALL_SH:-$here/fm1_install.sh}
say "Installing. Switch the FM-1 on with a data USB cable; it asks once before it writes."
status=0
if [ "$yes" = 1 ]; then sh "$inst" "$out/$pkg" --yes || status=$?; else sh "$inst" "$out/$pkg" || status=$?; fi
[ "$status" = 0 ] || { printf 'release: the install ended with code %s (see tools/fm1_install.py for what it means). The package is %s/%s: run  sh tools/fm1_install.sh %s/%s  to try again.\n' "$status" "$out" "$pkg" "$out" "$pkg" >&2; exit 1; }
say "Done: the FM-1 runs $ver."
