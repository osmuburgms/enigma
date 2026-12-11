#!/bin/bash
if [ $# -eq 0 ]; then
    echo "Error: Debe proporcionar una IP como argumento"
    echo "Uso: $0 <ip> [puerto_serial]"
    exit 1
fi

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"
cd "$SCRIPT_DIR/backend"

IP=$1
PORT=${2:-}
echo "Enviando IP: $IP"
if [ -n "$PORT" ]; then
    echo "Usando puerto serial: $PORT"
    sudo python3 serial_transmitter.py "$IP" "$PORT"
else
    sudo python3 serial_transmitter.py "$IP"
fi
