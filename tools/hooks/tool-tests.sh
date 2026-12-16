#!/usr/bin/env bash
# Runs the tool test suite before a commit that changes a Python file under tools/.
set -euo pipefail

if git diff --cached --quiet --diff-filter=ACMRD -- 'tools/*.py' 'tools/**/*.py'; then
  exit 0
else
  status=$?
  [[ $status == 1 ]] || exit "$status"
fi

cd "$(git rev-parse --show-toplevel)"
# Test fixtures must use their own repository and index.
while IFS= read -r name; do
  unset "$name"
done < <(git rev-parse --local-env-vars)

if [[ -x .venv/Scripts/python.exe ]]; then
  run=(.venv/Scripts/python.exe)
elif command -v uv >/dev/null 2>&1; then
  run=(uv run python)
else
  run=(python3)
fi
if ! out=$("${run[@]}" -m unittest discover -s tools 2>&1); then
  printf '%s\n' "$out" | tail -40 >&2
  echo "tool-tests: the tool test suite fails; fix it before committing a change under tools/" >&2
  exit 1
fi
