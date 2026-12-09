#!/usr/bin/env bash
# Runs the analysis of Codacy on this machine, with the rules of libmonero/monero-c and the exclusions of .codacy.yml. It needs the CLI
# of Codacy (npm install -g @codacy/analysis-cli) and an account (codacy-analysis login).
#
#   ./bin/check_codacy.sh                    the whole repository, which takes some minutes
#   ./bin/check_codacy.sh --files 'src/**'   what comes after the name goes to "codacy-analysis analyze"
set -euo pipefail

root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$root"

if ! command -v codacy-analysis > /dev/null; then
    echo "The CLI of Codacy is missing: npm install -g @codacy/analysis-cli, then codacy-analysis login" >&2
    exit 1
fi

# a file of its own: the extension writes .codacy/codacy.config.json, with the rules of the first remote that Codacy knows
config=.codacy/libmonero.config.json
report=.cache/codacy.json
mkdir -p .codacy .cache

echo "Reading the rules of libmonero/monero-c..."
# init refuses a file that is there: update-config reads again the rules of the one that init wrote
if [ -f "$config" ]; then
    read_rules=(update-config . --config-file "$config")
else
    read_rules=(init . --remote gh libmonero monero-c --config-file "$config")
fi
if ! codacy-analysis "${read_rules[@]}" --no-update-notifier > /dev/null; then
    [ -f "$config" ] || exit 1
    echo "Could not read them, using the ones of the last run" >&2
fi

rm -f "$report"
# it fails also for a rule that one of its tools can't read: what counts is the report
codacy-analysis analyze . --config-file "$config" --output-format json --output "$report" --no-update-notifier "$@" || true
if [ ! -f "$report" ]; then
    echo "The analysis wrote no report" >&2
    exit 1
fi

python3 - "$report" <<'PY'
import json
import re
import sys

with open(sys.argv[1], encoding="utf-8") as report_file:
    report = json.load(report_file)

# The site has these rules on and doesn't report them, while the tools of this machine do. cppcheck runs without the include folders, and
# flawfinder warns about every printf: those are left out only when the format is a string
literal_format = {
    "flawfinder_printf": r'\bprintf\s*\(\s*"',
    "flawfinder_fprintf": r'\bfprintf\s*\(\s*[^,]+,\s*"',
    "flawfinder_snprintf": r'\bsnprintf\s*\(\s*[^,]+,\s*[^,]+,\s*"',
}

def call_of(issue):
    # from the name of the function on, with the next lines: the format can be on one of them
    with open(issue["filePath"], encoding="utf-8", errors="replace") as source:
        lines = source.read().split("\n")
    first = (issue.get("line") or 1) - 1
    return "\n".join(lines[first:first + 3])[(issue.get("column") or 1) - 1:]

def is_noise(issue):
    if issue["patternId"] == "cppcheck_missingInclude":
        return True
    pattern = literal_format.get(issue["patternId"])
    return pattern is not None and re.match(pattern, call_of(issue)) is not None

levels = {"Error": "error", "High": "warning", "Warning": "warning"}
issues = [issue for issue in report["issues"] if not is_noise(issue)]
for issue in sorted(issues, key=lambda issue: (issue["filePath"], issue.get("line") or 1)):
    message = " ".join(issue["message"].split())
    print(f'{issue["filePath"]}:{issue.get("line") or 1}:{issue.get("column") or 1}: '
          f'{levels.get(issue.get("severity"), "info")}: {message} [{issue["patternId"]}]')

left_out = len(report["issues"]) - len(issues)
print(f"codacy: {len(issues)} findings, {left_out} left out that the site doesn't report")
sys.exit(1 if issues else 0)
PY
