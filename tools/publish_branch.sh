#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Add files to a branch of the repository this is run in (the branch `emulator`, which a site loads from a CDN), and push it.
# Two jobs of one release push the same branch, and the second push is refused when the first got there first: this fetches the
# branch again and tries again, so neither job loses its files. A branch that does not exist yet is made empty first (orphan).
#
#   sh tools/publish_branch.sh BRANCH "commit message" FILE [FILE...]
#
# The files are added at the top of the branch under their own names; a file that is already there with the same bytes is no change,
# and a different one is replaced. FM1_PUBLISH_TRIES (default 8) is how many times it tries.
set -eu

[ $# -ge 3 ] || { echo "usage: publish_branch.sh BRANCH MESSAGE FILE..." >&2; exit 2; }
branch=$1; msg=$2; shift 2
for f in "$@"; do [ -f "$f" ] || { echo "publish_branch: $f is not a file" >&2; exit 2; }; done

tries=${FM1_PUBLISH_TRIES:-8}
root=$(git rev-parse --show-toplevel)
tmp=$(mktemp -d "${TMPDIR:-/tmp}/publish.XXXXXX")
stage=$tmp/files
mkdir "$stage"
for f in "$@"; do cp "$f" "$stage/$(basename "$f")"; done
wt=$tmp/wt
cleanup() { git -C "$root" worktree remove --force "$wt" >/dev/null 2>&1 || true; git -C "$root" worktree prune >/dev/null 2>&1 || true; rm -rf "$tmp"; }
trap cleanup EXIT INT TERM

n=0
while [ "$n" -lt "$tries" ]; do
    n=$((n + 1))
    git -C "$root" worktree remove --force "$wt" >/dev/null 2>&1 || true
    rm -rf "$wt"
    rc=0
    git -C "$root" ls-remote --exit-code --heads origin "$branch" >/dev/null 2>&1 || rc=$?
    if [ "$rc" = 0 ]; then
        git -C "$root" fetch -q origin "$branch"
        git -C "$root" worktree add -q --detach "$wt" FETCH_HEAD
    elif [ "$rc" = 2 ]; then
        git -C "$root" worktree add -q --detach "$wt" HEAD
        git -C "$wt" checkout -q --orphan "$branch"
        git -C "$wt" rm -rq -f . >/dev/null 2>&1 || true
    else
        echo "publish_branch: could not reach origin (try $n of $tries)" >&2
        sleep $((n * 3)); continue
    fi
    for f in "$@"; do cp "$stage/$(basename "$f")" "$wt/"; done
    for f in "$@"; do git -C "$wt" add -- "$(basename "$f")"; done
    if git -C "$wt" diff --cached --quiet; then
        echo "publish_branch: nothing new on $branch"
        exit 0
    fi
    git -C "$wt" -c user.name="${GIT_AUTHOR_NAME:-github-actions[bot]}" -c user.email="${GIT_AUTHOR_EMAIL:-41898282+github-actions[bot]@users.noreply.github.com}" commit -q -m "$msg"
    if git -C "$wt" push -q origin "HEAD:refs/heads/$branch"; then
        echo "publish_branch: $branch has $(for f in "$@"; do printf '%s ' "$(basename "$f")"; done)(try $n)"
        exit 0
    fi
    echo "publish_branch: the push was refused (another job was first), trying again ($n of $tries)" >&2
    sleep $((n))
done
echo "publish_branch: gave up after $tries tries" >&2
exit 1
