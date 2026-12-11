import os
import threading
import time

try:
    import serial
    from serial.serialutil import SerialException
except ImportError:
    serial = None
    SerialException = Exception

DEFAULT_BAUDRATE = 115200
DEFAULT_TIMEOUT = 2
# Puertos UART nativos de Raspberry Pi 400 - Reciben datos de sensores/dispositivos
# /dev/ttyS0   -> TX:14, RX:15   (Bidireccional: recibe datos + transmite IP)
# /dev/ttyAMA2 -> TX:0,  RX:1    (Solo entrada de datos)
# /dev/ttyAMA3 -> TX:4,  RX:5    (Solo entrada de datos)
# /dev/ttyAMA4 -> TX:8,  RX:9    (Solo entrada de datos)
# /dev/ttyAMA5 -> TX:12, RX:13   (Solo entrada de datos)
DEFAULT_SERIAL_PORTS = [
    "/dev/ttyS0",      # Puerto principal - Bidireccional
    "/dev/ttyAMA2",
    "/dev/ttyAMA3",
    "/dev/ttyAMA4",
    "/dev/ttyAMA5",
]


def _parse_port_list(ports):
    if not ports:
        return DEFAULT_SERIAL_PORTS
    if isinstance(ports, str):
        return [port.strip() for port in ports.split(",") if port.strip()]
    return list(ports)


class SerialReceiver:
    """Recibe mensajes seriales JSON desde múltiples puertos.

    Cada línea recibida se entrega al callback de la aplicación para procesar
    con la misma lógica que los mensajes MQTT.
    """

    def __init__(self, ports=None, baudrate=DEFAULT_BAUDRATE, timeout=DEFAULT_TIMEOUT, app_callback=None):
        self.ports = _parse_port_list(ports or os.environ.get("SERIAL_INPUT_PORTS"))
        self.baudrate = baudrate
        self.timeout = timeout
        self.app_callback = app_callback
        self._threads = {}
        self._stop_event = threading.Event()
        self._serial_ports = {}

    def _log(self, message):
        print(f"[SERIAL RECEIVER] {message}")

    def _open_port(self, port_name):
        if serial is None:
            raise RuntimeError("pyserial no está instalado. Instala pyserial en el entorno de Python.")

        if port_name in self._serial_ports and self._serial_ports[port_name].is_open:
            return self._serial_ports[port_name]

        try:
            ser = serial.Serial(port_name, self.baudrate, timeout=self.timeout)
            self._serial_ports[port_name] = ser
            self._log(f"Puerto serial abierto: {port_name}")
            return ser
        except SerialException as e:
            self._log(f"No se pudo abrir el puerto serial {port_name}: {e}")
            return None

    def _close_port(self, port_name):
        ser = self._serial_ports.get(port_name)
        if ser is not None:
            try:
                if ser.is_open:
                    ser.close()
                    self._log(f"Puerto serial cerrado: {port_name}")
            except Exception as e:
                self._log(f"Error cerrando puerto serial {port_name}: {e}")
            finally:
                self._serial_ports.pop(port_name, None)

    def _read_loop(self, port_name):
        buffer = ""
        while not self._stop_event.is_set():
            ser = self._open_port(port_name)
            if not ser:
                time.sleep(5)
                continue

            try:
                raw_chunk = ser.read(ser.in_waiting or 1)
                if not raw_chunk:
                    continue

                try:
                    chunk = raw_chunk.decode("utf-8", errors="replace")
                except Exception:
                    chunk = raw_chunk.decode("latin-1", errors="replace")

                buffer += chunk
                while True:
                    if "\n" in buffer:
                        line, buffer = buffer.split("\n", 1)
                    elif "\r" in buffer:
                        line, buffer = buffer.split("\r", 1)
                    else:
                        break

                    line = line.strip()
                    if not line:
                        continue

                    self._log(f"Recibido en {port_name}: {line}")
                    if callable(self.app_callback):
                        self.app_callback(port_name, line)
            except SerialException as e:
                self._log(f"Error serial en {port_name}: {e}")
                self._close_port(port_name)
                time.sleep(5)
            except OSError as e:
                self._log(f"Error de E/S en {port_name}: {e}")
                self._close_port(port_name)
                time.sleep(5)
            except Exception as e:
                self._log(f"Error inesperado leyendo {port_name}: {e}")
                time.sleep(1)

    def start(self):
        if not callable(self.app_callback):
            raise ValueError("Se requiere app_callback para entregar mensajes seriales.")

        self._stop_event.clear()
        for port_name in self.ports:
            if port_name in self._threads:
                continue
            thread = threading.Thread(target=self._read_loop, args=(port_name,), daemon=True)
            self._threads[port_name] = thread
            thread.start()
            self._log(f"Hilo de lectura serial iniciado para {port_name}")

    def stop(self):
        self._stop_event.set()
        for port_name, thread in self._threads.items():
            if thread.is_alive():
                thread.join(timeout=2)
        for port_name in list(self._serial_ports.keys()):
            self._close_port(port_name)
        self._threads.clear()
