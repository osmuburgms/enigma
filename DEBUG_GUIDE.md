# Guía de Debugging - Imágenes en el Tablero

## Problema Reportado
Las tarjetas RFID se envían desde la ESP32, pero no aparecen en el tablero (sin imágenes).

## Checklist de Debugging

### 1. Verificar que los datos MQTT llegan al backend
En los logs del servidor, deberías ver:
```
[APP] Mensaje recibido desde MQTT guardian/sensores/rfid: {"tag":"...","esp":...,"sensor":...}
[LOGIC] Procesando RFID - UID: ...
[LOGIC] Tag colocado: ...
```

**Si NO ves estos logs**, significa que:
- [ ] La ESP32 no está conectada a WiFi
- [ ] La ESP32 no tiene la IP correcta del broker MQTT (localhost o 10.11.72.34)
- [ ] El tópico MQTT es incorrecto

**Solución**: En la ESP32, verifica:
1. Que WiFi está conectado
2. Que MQTT broker está correctamente configurado
3. Desde terminal, ejecuta:
   ```bash
   mosquitto_sub -h localhost -t "guardian/sensores/rfid"
   ```
   Deberías ver los mensajes RFID cuando pases las tarjetas.

### 2. Verificar formato del JSON desde ESP32
El JSON debe tener EXACTAMENTE este formato:
```json
{
  "tag": "73 77 06 05",
  "esp": 1,
  "sensor": 1,
  "card": true
}
```

**Problema detectado**: El código actual de ESP32 NO incluye el campo `"card"`
En enigma.ino línea ~360, falta agregar:
```cpp
doc["card"] = true;  // Agregar esta línea
```

### 3. Verificar configuración de ESP32s
Cada ESP32-C6 debe tener un ID único (1-5) que corresponda a su columna en el tablero.

En enigma.ino línea ~357:
```cpp
doc["esp"] = 1; // ❌ TODAS las ESP32s tienen esp=1
```

Debería ser:
- ESP32 de columna 1: `doc["esp"] = 1;`
- ESP32 de columna 2: `doc["esp"] = 2;`
- etc.

### 4. Verificar que el tablero se actualiza en el frontend
Abre el navegador (F12 > Console) y ejecuta:
```javascript
console.log(state.board);
```

Deberías ver algo como:
```javascript
{
  "color:1": "Rojo",
  "nacionalidad:2": "Inglés",
  "mascota:3": "Pez",
  ...
}
```

Si el objeto está vacío `{}`, significa que:
- Los datos no llegan del backend
- O el Socket.IO no está funcionando correctamente

### 5. Verificar imágenes existen
Las imágenes deben estar en:
```
frontend/images/chips/
  ├── houses/
  │   ├── red.jpg
  │   ├── blue.jpg
  │   ├── green.png
  │   ├── yellow.jpg
  │   └── white.png
  ├── nationality/
  │   ├── England.png
  │   ├── Sweden.png
  │   └── ...
  ├── pets/
  │   ├── dog.png
  │   ├── cat.png
  │   ├── fish.png
  │   └── ...
  ├── drinks/
  │   ├── tea.png
  │   ├── coffee.png
  │   └── ...
  └── sweets/
      ├── chocolate.png
      ├── cookies.png
      └── ...
```

Verifica que todos los archivos existen con los nombres correctos (sensibles a mayúsculas/minúsculas).

## Pruebas Manuales

### Desde el navegador (API HTTP)
```bash
curl -X POST http://10.11.72.34:5000/api/rfid \
  -H "Content-Type: application/json" \
  -d '{
    "tag": "73 77 06 05",
    "esp": 1,
    "sensor": 1,
    "card": true
  }'
```

### Desde MQTT
```bash
mosquitto_pub -h localhost -t "guardian/sensores/rfid" \
  -m '{"tag":"73 77 06 05","esp":1,"sensor":1,"card":true}'
```

## Cambios Necesarios

### 1. ESP32 - Agregar campo "card"
En `ESP32-C6/enigma.ino` alrededor de línea 360:

```cpp
// ANTES
StaticJsonDocument<128> doc;
doc["tag"] = uid;
doc["esp"] = 1;
doc["sensor"] = i + 1;

// DESPUÉS
StaticJsonDocument<128> doc;
doc["tag"] = uid;
doc["esp"] = 1;  // CAMBIAR esto en cada ESP32 (1-5)
doc["sensor"] = i + 1;
doc["card"] = true;  // ✅ AGREGAR ESTA LÍNEA
```

### 2. Verificar en línea 152 también
El mismo cambio debe hacerse en ambos lugares donde se envía el JSON.

