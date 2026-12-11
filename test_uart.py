#!/usr/bin/env python3
"""
Script de prueba para puertos UART de Raspberry Pi 400
Verifica conectividad y permisos de acceso a todos los puertos configurados
"""

import os
import sys
import subprocess
from pathlib import Path

# Añadir backend al path
sys.path.insert(0, os.path.join(os.path.dirname(__file__), 'backend'))

try:
    import serial
    HAS_SERIAL = True
except ImportError:
    HAS_SERIAL = False
    print("⚠️  pyserial no está instalado. Instala con: pip install pyserial")

# Configuración de puertos
UART_CONFIG = {
    "/dev/ttyS0": {"name": "UART0 (Principal)", "tx_pin": 14, "rx_pin": 15},
    "/dev/ttyAMA2": {"name": "uart2", "tx_pin": 0, "rx_pin": 1},
    "/dev/ttyAMA3": {"name": "uart3", "tx_pin": 4, "rx_pin": 5},
    "/dev/ttyAMA4": {"name": "uart4", "tx_pin": 8, "rx_pin": 9},
    "/dev/ttyAMA5": {"name": "uart5", "tx_pin": 12, "rx_pin": 13},
}

BAUDRATE = 115200

def check_port_exists(port):
    """Verifica que el archivo del puerto existe"""
    return Path(port).exists()

def check_port_readable(port):
    """Verifica que el puerto es legible"""
    try:
        return os.access(port, os.R_OK)
    except:
        return False

def check_port_writable(port):
    """Verifica que el puerto es escribible"""
    try:
        return os.access(port, os.W_OK)
    except:
        return False

def test_port_connection(port):
    """Intenta abrir el puerto para verificar conectividad"""
    if not HAS_SERIAL:
        return None, "pyserial no disponible"
    
    try:
        ser = serial.Serial(port, BAUDRATE, timeout=1)
        ser.close()
        return True, "Conexión exitosa"
    except serial.SerialException as e:
        return False, str(e)
    except Exception as e:
        return False, str(e)

def print_header(text):
    """Imprime un encabezado con formato"""
    print(f"\n{'='*60}")
    print(f"  {text}")
    print(f"{'='*60}")

def print_status(status, text):
    """Imprime un estado con icono"""
    icons = {
        "ok": "✓",
        "error": "✗",
        "warning": "⚠",
        "info": "ℹ"
    }
    print(f"  {icons.get(status, '?')} {text}")

def main():
    print_header("VERIFICACIÓN DE PUERTOS UART - Raspberry Pi 400")
    
    # 1. Verificar dependencias
    print_header("1. Verificar Dependencias")
    if HAS_SERIAL:
        print_status("ok", "pyserial está instalado")
    else:
        print_status("error", "pyserial NO está instalado")
        print("   Instala con: pip install pyserial")
    
    # 2. Verificar permisos
    print_header("2. Verificar Permisos de Usuario")
    username = os.getenv("USER", "unknown")
    print_status("info", f"Usuario actual: {username}")
    
    # Verificar si está en el grupo dialout
    try:
        result = subprocess.run(["groups"], capture_output=True, text=True)
        groups = result.stdout.strip()
        if "dialout" in groups:
            print_status("ok", f"Usuario en grupo dialout: {groups}")
        else:
            print_status("warning", f"Usuario NO en grupo dialout: {groups}")
            print("   Ejecuta: sudo usermod -a -G dialout $USER")
    except:
        pass
    
    # 3. Verificar puertos UART
    print_header("3. Verificar Disponibilidad de Puertos UART")
    ports_status = {}
    
    for port, info in UART_CONFIG.items():
        port_name = info["name"]
        print(f"\n  {port_name} ({port})")
        print(f"    Pines: TX={info['tx_pin']}, RX={info['rx_pin']}")
        
        # Verificar existencia
        exists = check_port_exists(port)
        status = "ok" if exists else "error"
        print_status(status, f"Archivo existe: {exists}")
        
        if exists:
            # Verificar permisos
            readable = check_port_readable(port)
            writable = check_port_writable(port)
            print_status("ok" if readable else "warning", f"Lectura: {readable}")
            print_status("ok" if writable else "warning", f"Escritura: {writable}")
            
            ports_status[port] = {
                "exists": True,
                "readable": readable,
                "writable": writable
            }
        else:
            ports_status[port] = {
                "exists": False,
                "readable": False,
                "writable": False
            }
    
    # 4. Verificar configuración en config.txt
    print_header("4. Verificar Configuración de config.txt")
    config_file = Path("/boot/firmware/config.txt")
    
    if config_file.exists():
        with open(config_file, 'r') as f:
            content = f.read()
        
        required_settings = [
            "enable_uart=1",
            "dtoverlay=uart2",
            "dtoverlay=uart3",
            "dtoverlay=uart4",
            "dtoverlay=uart5",
        ]
        
        for setting in required_settings:
            if setting in content:
                print_status("ok", f"Configurado: {setting}")
            else:
                print_status("warning", f"NO configurado: {setting}")
    else:
        print_status("warning", "config.txt no encontrado")
    
    # 5. Intentar conexión a puertos (si pyserial está disponible)
    if HAS_SERIAL:
        print_header("5. Prueba de Conexión a Puertos")
        
        for port, info in UART_CONFIG.items():
            if ports_status[port]["exists"]:
                success, message = test_port_connection(port)
                if success:
                    print_status("ok", f"{info['name']}: {message}")
                elif success is None:
                    print_status("info", f"{info['name']}: {message}")
                else:
                    print_status("error", f"{info['name']}: {message}")
            else:
                print_status("error", f"{info['name']}: Puerto no existe")
    
    # 6. Resumen
    print_header("6. Resumen y Recomendaciones")
    
    all_exist = all(s["exists"] for s in ports_status.values())
    all_readable = all(s["readable"] for s in ports_status.values() if s["exists"])
    all_writable = all(s["writable"] for s in ports_status.values() if s["exists"])
    
    if all_exist and all_readable and all_writable:
        print_status("ok", "Sistema UART completamente configurado ✓")
        print("\nPuedes iniciar el backend:")
        print("  python /home/pi400/enigma/backend/app.py")
    else:
        print_status("warning", "Se requiere configuración adicional")
        if not all_exist:
            print("\n  ✗ Algunos puertos no existen:")
            print("    - Verifica que config.txt tiene los overlays UART habilitados")
            print("    - Reinicia la Raspberry Pi después de editar config.txt")
        if not all_readable or not all_writable:
            print("\n  ✗ Problemas de permisos:")
            print("    - Ejecuta: sudo usermod -a -G dialout $USER")
            print("    - Cierra sesión y abre una nueva para aplicar cambios")
    
    print()

if __name__ == "__main__":
    main()
