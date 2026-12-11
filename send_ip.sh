#!/bin/bash
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"
cd "$SCRIPT_DIR/backend"
sudo python3 serial_transmitter.py "$@"
