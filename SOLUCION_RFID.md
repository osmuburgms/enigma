# Solución: Imágenes No Muestran en el Tablero

## Problema Identificado

Las tarjetas RFID **SÍ se están mandando** desde la ESP32, pero **NO aparecen en el tablero**. Hay varios posibles causas:

### Causa #1: Campo `"card"` falta en JSON de ESP32 ✅ CORREGIDO

**El Problema:**
La ESP32 enviaba:
```json
{"tag":"73 77 06 05","esp":1,"sensor":1}
```

Pero debería enviar:
```json
{"tag":"73 77 06 05","esp":1,"sensor":1,"card":true}
```

**Lo que pasaba:**
- El backend recibía el JSON pero NO lo procesaba correctamente
- El campo `"card"` es obligatorio para que el backend entienda si la tarjeta fue colocada (`true`) o retirada (`false`)

**Solución Implementada:**
He corregido el código en `ESP32-C6/enigma.ino` línea 354 agregando:
```cpp
doc["card"] = true;  // ← AGREGADO
```

### Causa #2: Cada ESP32 debe tener un ID único (1-5)

**El Problema:**
Todas las ESP32-C6 tienen `doc["esp"] = 1`, pero deberían tener IDs diferentes según su columna:
- ESP32 en columna 1: `doc["esp"] = 1;`
- ESP32 en columna 2: `doc["esp"] = 2;`
- etc.

**Solución:**
En cada ESP32, edita la línea 353 de `enigma.ino`:
```cpp
doc["esp"] = X;  // Cambiar X al número de columna (1-5)
```

### Causa #3: Las ESP32s pueden no estar conectadas a MQTT

**Síntoma:**
En los logs del servidor NO ves:
```
[APP] Mensaje recibido desde MQTT guardian/sensores/rfid
```

**Verificación:**
1. Abre una terminal y ejecuta:
   ```bash
   mosquitto_sub -h localhost -t "guardian/sensores/rfid" -v
   ```

2. Si NO ves mensajes cuando pasas las tarjetas, significa:
   - WiFi no está conectado en la ESP32
   - La IP del broker MQTT es incorrecta
   - El tópico MQTT es incorrecto

**Solución:**
En la ESP32, verifica:
- WiFi credentials (SSID/contraseña)
- IP del broker MQTT debe ser: `localhost` o `10.11.72.34`
- Tópico debe ser: `guardian/sensores/rfid`

## Pasos para Solucionar

### Paso 1: Actualizar código en ESP32
```cpp
// En ESP32-C6/enigma.ino línea ~353:

StaticJsonDocument<128> doc;
doc["tag"] = uid;
doc["esp"] = 1;  // ← Cambiar a tu número de columna (1-5)
doc["sensor"] = i + 1;
doc["card"] = true;  // ← Esto ya está agregado si actualizaste el archivo
```

### Paso 2: Recargar firmware en ESP32
1. Abre Arduino IDE
2. Abre `ESP32-C6/enigma.ino`
3. Selecciona el puerto y placa correcta
4. Sube el código (Sketch → Upload)

### Paso 3: Verificar que MQTT funciona
En terminal:
```bash
# Terminal 1: Escuchar mensajes RFID
mosquitto_sub -h localhost -t "guardian/sensores/rfid" -v

# Terminal 2: En otra sesión, pasar una tarjeta cerca del sensor
# Deberías ver: guardian/sensores/rfid {"tag":"...","esp":1,"sensor":...,"card":true}
```

### Paso 4: Simular RFID sin ESP32 (para testing)
Si no tienes ESP32 lista, prueba esto:
```bash
mosquitto_pub -h localhost -t "guardian/sensores/rfid" \
  -m '{"tag":"73 77 06 05","esp":1,"sensor":1,"card":true}'
```

Luego abre el navegador en `http://10.11.72.34:5000` y deberías ver:
- "Rojo" aparece en Casa 1, Fila Color
- La imagen roja del color rojo

### Paso 5: Ejecutar script de prueba
```bash
cd /home/pi400/enigma
chmod +x test_rfid_display.sh
./test_rfid_display.sh
```

## Debugging en Navegador

Si los datos aún no aparecen, abre la consola (F12) y ejecuta:

```javascript
// Ver el estado actual del tablero
console.log("Estado del tablero:", state.board);

// Ver el último tag procesado
console.log("Último tag:", state.lastTag);

// Ver estado de conexión
console.log("Conectado:", state.connected);

// Forzar recarga del estado
fetch('/api/game/status').then(r => r.json()).then(d => applyGameStatus(d));
```

## Debugging en Terminal

En el servidor, deberías ver logs como:
```
[APP] Mensaje recibido desde MQTT guardian/sensores/rfid: {"tag":"73 77 06 05","esp":1,"sensor":1,"card":true}
[APP] RFID válido - UID: 73 77 06 05, ESP: 1, Sensor: 1, card=True
[LOGIC] Procesando RFID - UID: 73 77 06 05, ESP: 1, Sensor: 1, card=True
[LOGIC] Tag colocado: 73 77 06 05 en (1, 1)
```

Si NO ves estos logs, significa que el RFID no está llegando al backend.

## Verificación de Archivos Necesarios

- [x] `backend/game_logic.py` - Lógica del juego ✓
- [x] `backend/app.py` - API y Socket.IO ✓
- [x] `frontend/js/app.js` - Cliente Socket.IO ✓
- [x] `ESP32-C6/enigma.ino` - Firmware ESP32 ✓ ACTUALIZADO
- [ ] `frontend/images/chips/houses/` - Imágenes de colores ← VERIFICA ESTAS
- [ ] `frontend/images/chips/nationality/` - Imágenes de nacionalidades
- [ ] `frontend/images/chips/pets/` - Imágenes de mascotas
- [ ] `frontend/images/chips/drinks/` - Imágenes de bebidas
- [ ] `frontend/images/chips/sweets/` - Imágenes de dulces

## Próximos Pasos

1. ✅ He actualizado `ESP32-C6/enigma.ino` con el campo `"card": true`
2. 📝 Tú debes:
   - Actualizar cada ESP32 con el ID correcto (1-5)
   - Recargar el firmware en todas las ESP32s
   - Verificar que las imágenes existen en las rutas correctas
   - Hacer pruebas con el script `test_rfid_display.sh`

3. Si aún no funciona:
   - Revisa los logs del backend para ver si llegan los RFID
   - Usa el script de prueba para simular RFIDs manualmente
   - Verifica la consola del navegador con los comandos de debugging

---

**Archivo de configuración para referencia:**
- Ver: [DEBUG_GUIDE.md](DEBUG_GUIDE.md)
