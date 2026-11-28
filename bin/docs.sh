#!/usr/bin/env bash
# Builds or serves the site of docs/mkdocs with the versions of docs/mkdocs/requirements.txt, which are installed in .cache, again
# when the requirements change. It needs python3 with pip, and no build of the library.
#
#   ./bin/docs.sh serve   the site at http://127.0.0.1:8000/monero-c/, rebuilt at every change
#   ./bin/docs.sh build   the site in docs/mkdocs/site, strict, as in CI
set -euo pipefail

root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
requirements="$root/docs/mkdocs/requirements.txt"

command=${1:-serve}
case "$command" in
    serve) args=(serve);;
    build) args=(build --strict);;
    *) echo "usage: $0 [serve|build]" >&2; exit 1;;
esac

# in a folder of its own, not in a virtual environment: Debian and Ubuntu need python3-venv for one
packages="$root/.cache/mkdocs-$(sha256sum "$requirements" | cut -c1-12)"
if [ ! -f "$packages/.installed" ]; then
    rm -rf "$packages"
    python3 -m pip install --quiet --disable-pip-version-check --require-hashes --target "$packages" -r "$requirements"
    touch "$packages/.installed"
fi

cd "$root/docs/mkdocs"
# the hooks leave no __pycache__ in the folder of the docs
export PYTHONDONTWRITEBYTECODE=1
# exec: who stops this script, as the stop button of VS Code, stops the server
PYTHONPATH="$packages" exec python3 -m mkdocs "${args[@]}"
