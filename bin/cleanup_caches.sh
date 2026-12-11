#!/usr/bin/env bash
# Deletes the caches of the repository that nothing can restore any more: the ones of a pull request that is closed or merged (the ref
# refs/pull/<number>/merge, which only that pull request reads) and the ones of a branch that no longer exists. The caches of the default branch,
# which every pull request reads, and the ones of open pull requests and of existing branches are not touched. Run by cleanup-caches.yml.
#
#   GH_REPO=owner/name ./bin/cleanup_caches.sh --dry-run    lists what it would delete
#   GH_REPO=owner/name ./bin/cleanup_caches.sh              deletes it, with the permission to delete caches
set -euo pipefail

dry_run=0
case "${1:-}" in
    "") ;;
    --dry-run) dry_run=1 ;;
    *) echo "usage: $0 [--dry-run]" >&2; exit 2 ;;
esac

: "${GH_REPO:?set GH_REPO to owner/name}"
default_branch=$(gh repo view --json defaultBranchRef --jq .defaultBranchRef.name)

# the answers, by pull request and by branch: a pull request or a branch has many caches
declare -A gone=()

# 0 (true) when the pull request is closed or merged. A failed query stops the script, it does not count as closed
pull_request_is_closed() {
    local number=$1 state
    if [ -z "${gone[pr:$number]+x}" ]; then
        state=$(gh pr view "$number" --json state --jq .state)
        if [ "$state" = OPEN ]; then gone[pr:$number]=0; else gone[pr:$number]=1; fi
    fi
    [ "${gone[pr:$number]}" = 1 ]
}

# 0 (true) when the branch does not exist: only the 404 of the API says so, any other error stops the script
branch_is_gone() {
    local branch=$1 encoded out
    if [ -z "${gone[branch:$branch]+x}" ]; then
        encoded=$(printf '%s' "$branch" | sed 's|/|%2F|g')
        if out=$(gh api "repos/$GH_REPO/branches/$encoded" --silent 2>&1); then
            gone[branch:$branch]=0
        elif grep -q 'HTTP 404' <<< "$out"; then
            gone[branch:$branch]=1
        else
            echo "could not look for the branch $branch: $out" >&2
            exit 1
        fi
    fi
    [ "${gone[branch:$branch]}" = 1 ]
}

# a failed list stops the script here, and a cache that can not be deleted does not stop the others
caches=$(gh cache list --limit 1000 --json id,ref,sizeInBytes,key --jq '.[] | "\(.id) \(.ref) \(.sizeInBytes) \(.key)"')
failed=0
total=0
count=0
while read -r id ref size key; do
    [ -n "$id" ] || continue
    case "$ref" in
        refs/pull/*/merge | refs/pull/*/head)
            number=${ref#refs/pull/}
            number=${number%%/*}
            pull_request_is_closed "$number" || continue
            why="pull request $number is closed"
            ;;
        refs/heads/*)
            branch=${ref#refs/heads/}
            [ "$branch" != "$default_branch" ] || continue
            branch_is_gone "$branch" || continue
            why="branch $branch is gone"
            ;;
        *) continue ;;
    esac
    if [ "$dry_run" = 1 ]; then
        echo "would delete $id ($((size / 1000000)) MB) $key: $why"
    elif gh cache delete "$id"; then
        echo "deleted $id ($((size / 1000000)) MB) $key: $why"
    else
        echo "::warning::could not delete the cache $id of $key"
        failed=1
        continue
    fi
    total=$((total + size))
    count=$((count + 1))
done <<< "$caches"

echo "$count caches, $((total / 1000000)) MB"
exit "$failed"
