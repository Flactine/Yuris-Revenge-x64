#!/usr/bin/env bash
# Runs the tool test suite before a commit that changes a Python file under tools/.
set -euo pipefail

if [[ ${1:-} == --push ]]; then
  :
elif git diff --cached --quiet --diff-filter=ACMRD -- 'tools/*.py' 'tools/**/*.py'; then
  exit 0
else
  status=$?
  [[ $status == 1 ]] || exit "$status"
fi

cd "$(git rev-parse --show-toplevel)"
# VC6 response files are Latin-1. Keep fixtures off a Unicode Windows profile
# when the checkout has an ASCII path. Leave the user's environment unchanged.
if [[ ${OSTYPE:-} == msys* && -f tools/push_check.py ]]; then
  scratch=$(git rev-parse --path-format=absolute --git-path yr-checks/tmp)
  if LC_ALL=C grep -qE '^[ -~]+$' <<<"$scratch"; then
    mkdir -p "$scratch"
    export TMPDIR="$scratch" TMP="$scratch" TEMP="$scratch"
  fi
fi
# Test fixtures must use their own repository and index.
while IFS= read -r name; do
  unset "$name"
done < <(git rev-parse --local-env-vars)

configured=$(git config --get yr.toolTestsPython) || {
  status=$?
  [[ $status == 1 ]] || exit "$status"
}
configuredPath=$(git config --get yr.toolTestsPythonPath) || {
  status=$?
  [[ $status == 1 ]] || exit "$status"
}
if [[ -n $configuredPath ]]; then
  separator=:
  if [[ ${OSTYPE:-} == msys* || ${OSTYPE:-} == cygwin* ]]; then separator=';'; fi
  export PYTHONPATH="$configuredPath${PYTHONPATH:+$separator$PYTHONPATH}"
fi
if [[ -n $configured ]]; then
  run=("$configured")
elif [[ -x .venv/Scripts/python.exe ]]; then
  run=(.venv/Scripts/python.exe)
elif command -v uv >/dev/null 2>&1; then
  run=(uv run python)
else
  run=(python3)
fi
if [[ ${1:-} == --push ]]; then
  exec "${run[@]}" -B tools/push_check.py --push
fi
if [[ -f tools/push_check.py ]]; then
  exec "${run[@]}" -B tools/push_check.py --tools
fi
if ! out=$("${run[@]}" -m unittest discover -s tools 2>&1); then
  printf '%s\n' "$out" | tail -40 >&2
  echo "tool-tests: the tool test suite fails; fix it before committing a change under tools/" >&2
  exit 1
fi
