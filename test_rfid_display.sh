#!/bin/bash
# Script de prueba - Verificar que los datos RFID se reciben y se muestran

echo "═══════════════════════════════════════════════════════════════════"
echo "PRUEBA 1: Verificar que el broker MQTT está recibiendo los datos"
echo "═══════════════════════════════════════════════════════════════════"
echo ""
echo "Ejecutando en otra terminal:"
echo "  mosquitto_sub -h localhost -t 'guardian/sensores/rfid' -v"
echo ""
echo "Si ves mensajes como este, la ESP32 está conectada:"
echo "  guardian/sensores/rfid {\"tag\":\"73 77 06 05\",\"esp\":1,\"sensor\":1,\"card\":true}"
echo ""
echo "Presiona ENTER para continuar..."
read

echo ""
echo "═══════════════════════════════════════════════════════════════════"
echo "PRUEBA 2: Simular un RFID desde la terminal (sin ESP32)"
echo "═══════════════════════════════════════════════════════════════════"
echo ""
echo "Enviando un RFID de prueba..."
mosquitto_pub -h localhost -t "guardian/sensores/rfid" \
  -m '{"tag":"73 77 06 05","esp":1,"sensor":1,"card":true}'

echo ""
echo "Verifica en la terminal del servidor que dice:"
echo "  [APP] Mensaje recibido desde MQTT guardian/sensores/rfid"
echo "  [APP] RFID válido - UID: 73 77 06 05"
echo "  [LOGIC] Tag colocado: 73 77 06 05"
echo ""
echo "En el navegador (http://10.11.72.34:5000), deberías ver:"
echo "  ✓ Aparece 'Rojo' en Casa 1, Fila Color"
echo "  ✓ En la consola del navegador: console.log(state.board) muestra el dato"
echo ""
echo "Presiona ENTER para continuar..."
read

echo ""
echo "═══════════════════════════════════════════════════════════════════"
echo "PRUEBA 3: Verificar imágenes en el navegador"
echo "═══════════════════════════════════════════════════════════════════"
echo ""
echo "Abre la consola del navegador (F12) y ejecuta:"
echo "  console.log(state.board)"
echo ""
echo "Deberías ver un objeto como:"
echo '  {"color:1": "Rojo", "nacionalidad:1": "...", ...}'
echo ""
echo "Si está vacío {}, significa que los datos no llegaron al frontend."
echo ""

echo "═══════════════════════════════════════════════════════════════════"
echo "PRUEBA 4: Verificar que las imágenes existen"
echo "═══════════════════════════════════════════════════════════════════"
echo ""

# Verificar imágenes
IMAGES_OK=true

echo "Verificando imágenes de colores..."
for img in "red.jpg" "blue.jpg" "green.png" "yellow.jpg" "white.png"; do
  if [ -f "frontend/images/chips/houses/$img" ]; then
    echo "  ✓ $img"
  else
    echo "  ✗ FALTA: $img"
    IMAGES_OK=false
  fi
done

echo ""
echo "Verificando imágenes de nacionalidades..."
for img in "England.png" "Sweden.png" "Denmark.png" "Norway.png" "Germany.png"; do
  if [ -f "frontend/images/chips/nationality/$img" ]; then
    echo "  ✓ $img"
  else
    echo "  ✗ FALTA: $img"
    IMAGES_OK=false
  fi
done

echo ""
echo "Verificando imágenes de mascotas..."
for img in "dog.png" "cat.png" "bird.png" "fish.png" "horse.png"; do
  if [ -f "frontend/images/chips/pets/$img" ]; then
    echo "  ✓ $img"
  else
    echo "  ✗ FALTA: $img"
    IMAGES_OK=false
  fi
done

echo ""
echo "Verificando imágenes de bebidas..."
for img in "tea.png" "coffee.png" "milk.png" "juice.png" "water.png"; do
  if [ -f "frontend/images/chips/drinks/$img" ]; then
    echo "  ✓ $img"
  else
    echo "  ✗ FALTA: $img"
    IMAGES_OK=false
  fi
done

echo ""
echo "Verificando imágenes de dulces..."
for img in "chocolate.png" "cookies.png" "pallette.png" "candy.png" "marshmallows.png"; do
  if [ -f "frontend/images/chips/sweets/$img" ]; then
    echo "  ✓ $img"
  else
    echo "  ✗ FALTA: $img"
    IMAGES_OK=false
  fi
done

echo ""
if [ "$IMAGES_OK" = true ]; then
  echo "✓ Todas las imágenes están presentes"
else
  echo "✗ Faltan algunas imágenes"
fi

echo ""
echo "═══════════════════════════════════════════════════════════════════"
echo "RESUMEN"
echo "═══════════════════════════════════════════════════════════════════"
echo ""
echo "Si TODOS los datos aparecen en el tablero después de la PRUEBA 2,"
echo "el problema está resuelto. Ahora:"
echo ""
echo "1. Recarga el código en la ESP32 con el cambio de 'card': true"
echo "2. Verifica que cada ESP32-C6 tiene un ID único (1-5 en 'esp')"
echo "3. Prueba con las tarjetas RFID"
echo ""
