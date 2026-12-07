#!/usr/bin/env bash
# Runs the VS Code Code Spell Checker engine on the files of git, using the word list and the ignored paths of the workspace.
set -euo pipefail

root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
version=${CSPELL_VERSION:-}
if [ -z "$version" ]; then
    echo "Set CSPELL_VERSION to the version of cspell to run" >&2
    exit 1
fi

temp_dir=$(mktemp -d)
config="$temp_dir/cspell.json"
files="$temp_dir/files.txt"
trap 'rm -f "$config" "$files"; rmdir "$temp_dir"' EXIT

python3 - "$root/.vscode/settings.json" "$config" "$root" <<'PY'
import json
import re
import sys

settings_path, config_path, root = sys.argv[1:]
with open(settings_path, encoding="utf-8") as settings_file:
    settings = settings_file.read()

def read_list(name):
    match = re.search(rf'"cSpell\.{name}"\s*:\s*(\[[^\]]*\])', settings)
    if match is None:
        print(f"Could not read cSpell.{name} from {settings_path}", file=sys.stderr)
        sys.exit(1)
    return json.loads(match.group(1))

# the config is in a temporary folder: the ignored paths are relative to the one of the repository
config = {"words": read_list("words"), "ignorePaths": read_list("ignorePaths"), "globRoot": root}
with open(config_path, "w", encoding="utf-8") as config_file:
    json.dump(config, config_file)
PY

cd "$root"
# check the files of git, without the submodules, build outputs or untracked files
git ls-files -z | grep -zv '^external/' | xargs -0 -I{} printf '%s/%s\n' "$root" "{}" > "$files"
npm_config_loglevel=error npm exec --yes --package="cspell@$version" -- \
    cspell --config "$config" --file-list "$files" --no-progress --no-summary
