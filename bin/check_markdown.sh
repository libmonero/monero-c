#!/usr/bin/env bash
# Checks the Markdown files of git with markdownlint, with the rules of .markdownlint-cli2.jsonc. The version is read from the Markdown
# workflow, and it needs Node.js 22 or newer.
#
#   ./bin/check_markdown.sh          reports the problems, and fails when there are some
#   ./bin/check_markdown.sh --fix    fixes the ones that it can
set -euo pipefail

root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
workflow="$root/.github/workflows/markdown.yml"

version=$(sed -n 's/^ *MARKDOWNLINT_CLI2_VERSION: *//p' "$workflow")
if [ -z "$version" ]; then
    echo "Could not read the version of markdownlint-cli2 from $workflow" >&2
    exit 1
fi

# the files of git, which has no file of the submodules; no script of a package runs when it is installed
cd "$root"
git ls-files -z '*.md' | npm_config_loglevel=error npm_config_ignore_scripts=true \
    xargs -0 npm exec --yes --package="markdownlint-cli2@$version" -- markdownlint-cli2 "$@"
