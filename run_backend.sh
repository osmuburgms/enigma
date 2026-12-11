#!/bin/bash

# Lightweight wrapper to run the backend inside the project's .venv
cd "$(dirname "$0")"

# Ensure the virtualenv exists
if [ ! -x ".venv/bin/python" ]; then
  echo ".venv not found or python not executable" >&2
  exit 1
fi

# Activate the venv (this is optional but helps some tools)
# shellcheck source=/dev/null
. .venv/bin/activate

# Export helpful env vars
export VIRTUAL_ENV="${VIRTUAL_ENV:-$(pwd)/.venv}"
export PATH="$VIRTUAL_ENV/bin:$PATH"
export PYTHONPATH="${PYTHONPATH:-$VIRTUAL_ENV/lib/python3.13/site-packages}"

# Exec the backend using the venv python
exec "$VIRTUAL_ENV/bin/python" -u backend/app.py
