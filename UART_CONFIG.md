# Configuración de Puertos UART - Raspberry Pi 400

## Estado Actual
Los puertos UART están habilitados en `/boot/firmware/config.txt`:
```
enable_uart=1
dtoverlay=uart2
dtoverlay=uart3
dtoverlay=uart4
dtoverlay=uart5
```

## Mapeo de Puertos UART

| Puerto Dispositivo | Overlay  | TX Pin | RX Pin | Velocidad   | Uso Actual          |
|--------------------|----------|--------|--------|-------------|---------------------|
| `/dev/ttyS0`       | UART0    | 14     | 15     | 115200 bps  | Transmisión IP (ESP32) |
| `/dev/ttyAMA2`     | uart2    | 0      | 1      | 115200 bps  | Serial Receiver 1   |
| `/dev/ttyAMA3`     | uart3    | 4      | 5      | 115200 bps  | Serial Receiver 2   |
| `/dev/ttyAMA4`     | uart4    | 8      | 9      | 115200 bps  | Serial Receiver 3   |
| `/dev/ttyAMA5`     | uart5    | 12     | 13     | 115200 bps  | Serial Receiver 4   |

## Diagrama de Pines (Raspberry Pi 400)

```
GPIO0  (TX-AMA2) ──────────────────── GPIO1  (RX-AMA2)
GPIO4  (TX-AMA3) ──────────────────── GPIO5  (RX-AMA3)
GPIO8  (TX-AMA4) ──────────────────── GPIO9  (RX-AMA4)
GPIO12 (TX-AMA5) ──────────────────── GPIO13 (RX-AMA5)
GPIO14 (TX-S0)   ──────────────────── GPIO15 (RX-S0)
```

## Configuración en Python

### Serial Receiver (múltiples puertos)
```python
from serial_receiver import SerialReceiver

# Usa todos los puertos UART configurados
receiver = SerialReceiver(
    ports=[
        "/dev/ttyAMA2",
        "/dev/ttyAMA3", 
        "/dev/ttyAMA4",
        "/dev/ttyAMA5"
    ],
    baudrate=115200
)
receiver.start()
```

### Serial Transmitter (transmisión de IP)
```python
from serial_transmitter import SerialIPTransmitter

# Envía IP a ESP32 por el puerto principal
transmitter = SerialIPTransmitter(port="/dev/ttyS0", baudrate=115200)
transmitter.send_mqtt_ip("192.168.1.100")
```

## Verificación de Puertos

Verificar que los puertos están disponibles:
```bash
ls -l /dev/ttyS0 /dev/ttyAMA*
```

Debería mostrar:
```
crw-rw---- 1 root dialout 4, 64 ... /dev/ttyS0
crw-rw---- 1 root dialout 204, 66 ... /dev/ttyAMA2
crw-rw---- 1 root dialout 204, 67 ... /dev/ttyAMA3
crw-rw---- 1 root dialout 204, 68 ... /dev/ttyAMA4
crw-rw---- 1 root dialout 204, 69 ... /dev/ttyAMA5
```

## Conexión de Dispositivos

### Ejemplo: Conectar ESP32 a GPIO0/1 (uart2)

```
ESP32      ↔  Raspberry Pi 400
TX  ────────── GPIO1 (RX-AMA2)
RX  ────────── GPIO0 (TX-AMA2)
GND ────────── GND
```

### Ejemplo: Conectar módulo RFID a GPIO4/5 (uart3)

```
RFID       ↔  Raspberry Pi 400
TX  ────────── GPIO5 (RX-AMA3)
RX  ────────── GPIO4 (TX-AMA3)
GND ────────── GND
```

## Permisos de Acceso

Para que el usuario `pi400` acceda a los puertos sin `sudo`:

```bash
sudo usermod -a -G dialout pi400
# Luego reinicia sesión o ejecuta:
newgrp dialout
```

## Troubleshooting

### Puertos no aparecen
```bash
# Verificar que los overlays están cargados
dtparam -l | grep uart
```

### Error "Permission denied"
```bash
# Verificar permisos
ls -l /dev/ttyAMA*
# Agregar usuario al grupo dialout si es necesario
sudo usermod -a -G dialout $(whoami)
```

### Probar conexión
```bash
# Instalar minicom
sudo apt install minicom

# Probar puerto ttyAMA2
minicom -D /dev/ttyAMA2 -b 115200
```
