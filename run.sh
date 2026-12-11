#!/bin/bash
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

# Activar el entorno virtual para asegurar que las dependencias estén en el PYTHONPATH
if [ -f "$SCRIPT_DIR/.venv/bin/activate" ]; then
  # shellcheck source=/dev/null
  source "$SCRIPT_DIR/.venv/bin/activate"
elif [ -f "$SCRIPT_DIR/venv/bin/activate" ]; then
  # shellcheck source=/dev/null
  source "$SCRIPT_DIR/venv/bin/activate"
else
  echo "ERROR: No se encontró el entorno virtual .venv ni venv"
  exit 1
fi

# Ejecutar usando el intérprete absoluto del entorno virtual para evitar ambigüedades
if [ -x "$SCRIPT_DIR/.venv/bin/python" ]; then
  exec "$SCRIPT_DIR/.venv/bin/python" -u "$SCRIPT_DIR/backend/app.py"
elif [ -x "$SCRIPT_DIR/venv/bin/python" ]; then
  exec "$SCRIPT_DIR/venv/bin/python" -u "$SCRIPT_DIR/backend/app.py"
else
  # Fallback
  exec python "$SCRIPT_DIR/backend/app.py"
fi