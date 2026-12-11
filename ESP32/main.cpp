#include <Arduino.h>
#include <EEPROM.h>
#include <WiFi.h>
#include <WebServer.h>
#include <SPI.h>
#include <MFRC522.h>
#include <PubSubClient.h>

//=====================================================
// CONFIGURACION
//=====================================================

const uint8_t ESP_ID = 5;
const uint8_t NUM_READERS = 5;

// Chip Select de cada RC522
const uint8_t RFID_SS[NUM_READERS] = {
  13, 15, 33, 25, 5
};

// Reset independiente para cada RC522
const uint8_t RFID_RST[NUM_READERS] = {
  14, 4, 32, 26, 27
};

const uint8_t LED_PIN = 2;

// ─── Modo AP — red de configuración ─────────────────────────────────────
#define AP_SSID_BASE  "esp32_config"
// #define AP_PASSWORD "12345678"

// ─── EEPROM ─────────────────────────────────────────────────────────────
const size_t EEPROM_SIZE = 512;
const uint8_t EEPROM_MAGIC = 0xA5;
const int EEPROM_MAGIC_ADDR = 0;
const int EEPROM_BROKER_ADDR = 1;
const int EEPROM_CRED_START = 5;   // despues de magic(1) + ip(4)
const uint8_t MAX_CREDENTIALS = 3;

struct StoredCredential {
  uint8_t valid;
  char    ssid[33];
  char    password[65];
};
StoredCredential credentials[MAX_CREDENTIALS];

WebServer server(80);
bool apMode = false;
bool apOnlyBroker = false;
int mqttFailCount = 0;
const int MQTT_MAX_FAILS = 3;

//=====================================================
// WIFI Y MQTT
//=====================================================

const char *ssid = "SSID";
const char *password = "PSSWD";
const bool wifiRequiresPassword = false; // true -> red cerrada, false -> red abierta

WiFiClient espClient;
PubSubClient client(espClient);

IPAddress mqttServerIp(192, 168, 88, 2);
const int mqtt_port = 1883;
const char *mqtt_topic = "guardian/sensores/rfid";
const char *esp_status_topic = "guardian/esp/status";

unsigned long lastWifiAttempt = 0;
unsigned long lastMqttAttempt = 0;
unsigned long lastEspStatusPublish = 0;
String serial0Buffer;
void publishEspStatus(bool connected);

//=====================================================
// OBJETOS RFID
//=====================================================

MFRC522 readers[NUM_READERS] = {
  MFRC522(RFID_SS[0], RFID_RST[0]),
  MFRC522(RFID_SS[1], RFID_RST[1]),
  MFRC522(RFID_SS[2], RFID_RST[2]),
  MFRC522(RFID_SS[3], RFID_RST[3]),
  MFRC522(RFID_SS[4], RFID_RST[4])
};

//=====================================================
// VARIABLES
//=====================================================

bool cardPresent[NUM_READERS] = {
  false, false, false, false, false
};

String lastUid[NUM_READERS] = {
  "", "", "", "", ""
};

//=====================================================
// EEPROM — credenciales WiFi
//=====================================================

int eepromCredOffset(int index) {
  return EEPROM_CRED_START + index * (int)sizeof(StoredCredential);
}

void writeCredentialToEeprom(int index) {
  EEPROM.put(eepromCredOffset(index), credentials[index]);
  bool ok = EEPROM.commit();
  Serial.printf("[EEPROM] commit credencial slot %d: %s\n", index, ok ? "OK" : "FALLO");
}

void loadCredentials() {
  for (int i = 0; i < MAX_CREDENTIALS; i++) {
    EEPROM.get(eepromCredOffset(i), credentials[i]);
    if (credentials[i].valid != 1) {
      credentials[i].valid = 0;
    }
  }
}

void setCredential(int index, const String &s, const String &p) {
  memset(&credentials[index], 0, sizeof(StoredCredential));
  credentials[index].valid = 1;
  strncpy(credentials[index].ssid, s.c_str(), 32);
  credentials[index].ssid[32] = '\0';
  strncpy(credentials[index].password, p.c_str(), 64);
  credentials[index].password[64] = '\0';
}

void saveCredential(const String &s, const String &p) {
  // 1) ¿Ya existe el SSID?
  for (int i = 0; i < MAX_CREDENTIALS; i++) {
    if (credentials[i].valid && String(credentials[i].ssid) == s) {
      setCredential(i, s, p);
      writeCredentialToEeprom(i);
      Serial.printf("[EEPROM] Red \"%s\" actualizada (slot %d)\n", s.c_str(), i);
      return;
    }
  }

  // 2) ¿Hay una posicion vacia?
  for (int i = 0; i < MAX_CREDENTIALS; i++) {
    if (!credentials[i].valid) {
      setCredential(i, s, p);
      writeCredentialToEeprom(i);
      Serial.printf("[EEPROM] Red \"%s\" guardada (slot %d)\n", s.c_str(), i);
      return;
    }
  }

  // 3) Todo ocupado -> desplazar
  for (int i = MAX_CREDENTIALS - 1; i > 0; i--) {
    credentials[i] = credentials[i - 1];
    writeCredentialToEeprom(i);
  }
  setCredential(0, s, p);
  writeCredentialToEeprom(0);
  Serial.printf("[EEPROM] Slots llenos: nueva red \"%s\" en slot 0\n", s.c_str());
}

void printStoredCredentials() {
  Serial.println("Credenciales WiFi en EEPROM:");
  for (int i = 0; i < MAX_CREDENTIALS; i++) {
    if (credentials[i].valid) {
      Serial.printf("  [%d] %s\n", i, credentials[i].ssid);
    } else {
      Serial.printf("  [%d] (vacio)\n", i);
    }
  }
}

//=====================================================
// UTILIDADES
//=====================================================

String uidToString(MFRC522 &reader)
{
  String uidStr;

  for (byte i = 0; i < reader.uid.size; i++)
  {
    if (reader.uid.uidByte[i] < 0x10)
    {
      uidStr += "0";
    }

    uidStr += String(reader.uid.uidByte[i], HEX);

    if (i < reader.uid.size - 1)
    {
      uidStr += " ";
    }
  }

  uidStr.toUpperCase();

  return uidStr;
}

bool isPrintableIpChar(char value)
{
  return (value >= '0' && value <= '9') || value == '.';
}

String extractIpFromText(const String &text)
{
  String candidate;

  for (unsigned int i = 0; i < text.length(); i++)
  {
    char ch = text.charAt(i);

    if (isdigit(ch) || ch == '.')
    {
      candidate += ch;
    }
    else if (candidate.length() > 0 && (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' || ch == '"' || ch == '\'' || ch == ',' || ch == ';'))
    {
      break;
    }
  }

  return candidate;
}

bool parseBrokerIp(const String &text, IPAddress &outIp)
{
  String candidate = extractIpFromText(text);
  if (candidate.length() == 0)
  {
    return false;
  }

  int octet0 = 0;
  int octet1 = 0;
  int octet2 = 0;
  int octet3 = 0;

  if (sscanf(candidate.c_str(), "%d.%d.%d.%d", &octet0, &octet1, &octet2, &octet3) != 4)
  {
    return false;
  }

  if (octet0 < 0 || octet0 > 255 ||
      octet1 < 0 || octet1 > 255 ||
      octet2 < 0 || octet2 > 255 ||
      octet3 < 0 || octet3 > 255)
  {
    return false;
  }

  outIp = IPAddress(octet0, octet1, octet2, octet3);
  return true;
}

void publishTelemetry(const String &payload)
{
  Serial.println(payload);

  if (!client.connected())
  {
    Serial.println("MQTT: cliente no conectado; se omite publish");
    return;
  }

  bool ok = client.publish(mqtt_topic, payload.c_str());
  Serial.printf("MQTT publish -> %s (%s)\n",
                payload.c_str(),
                ok ? "ok" : "fail");
}

void saveBrokerIpToEEPROM(const IPAddress &ip)
{
  EEPROM.write(EEPROM_MAGIC_ADDR, EEPROM_MAGIC);
  EEPROM.write(EEPROM_BROKER_ADDR + 0, ip[0]);
  EEPROM.write(EEPROM_BROKER_ADDR + 1, ip[1]);
  EEPROM.write(EEPROM_BROKER_ADDR + 2, ip[2]);
  EEPROM.write(EEPROM_BROKER_ADDR + 3, ip[3]);
  bool ok = EEPROM.commit();
  Serial.printf("[EEPROM] commit broker IP: %s\n", ok ? "OK" : "FALLO");
}

bool loadBrokerIpFromEEPROM()
{
  if (EEPROM.read(EEPROM_MAGIC_ADDR) != EEPROM_MAGIC)
  {
    return false;
  }

  mqttServerIp = IPAddress(
      EEPROM.read(EEPROM_BROKER_ADDR + 0),
      EEPROM.read(EEPROM_BROKER_ADDR + 1),
      EEPROM.read(EEPROM_BROKER_ADDR + 2),
      EEPROM.read(EEPROM_BROKER_ADDR + 3));

  return true;
}

void setBrokerIp(const IPAddress &newIp)
{
  mqttServerIp = newIp;
  saveBrokerIpToEEPROM(mqttServerIp);
  client.setServer(mqttServerIp, mqtt_port);
  client.disconnect();

  if (loadBrokerIpFromEEPROM())
  {
    Serial.printf("EEPROM: broker verificado como %s\n", mqttServerIp.toString().c_str());
  }
  else
  {
    Serial.println("EEPROM: no se pudo verificar el broker guardado");
  }

  String message = "Broker MQTT actualizado a " + mqttServerIp.toString() + " y guardado en EEPROM";
  Serial.println(message);

  String payload = "{";
  payload += "\"tag\": \"broker_ip\",";
  payload += "\"esp\": " + String(ESP_ID) + ",";
  payload += "\"ip\": \"" + mqttServerIp.toString() + "\"";
  payload += "}";

  publishTelemetry(payload);
}

void processSerialLine(String line)
{
  line.trim();

  if (line.length() == 0)
  {
    return;
  }

  Serial.printf("Serial RX [UART0]: %s\n", line.c_str());

  IPAddress newIp;
  if (newIp.fromString(line) || parseBrokerIp(line, newIp))
  {
    setBrokerIp(newIp);
    return;
  }

  String message = "IP invalida recibida: " + line + " (esperado formato 192.168.1.10)";
  Serial.println(message);
}

void pollSerialCommands(String &buffer)
{
  static unsigned long lastActivity = 0;

  while (Serial.available() > 0)
  {
    char value = static_cast<char>(Serial.read());

    if (value == '\r')
    {
      continue;
    }

    if (value == '\n')
    {
      processSerialLine(buffer);
      buffer = "";
      lastActivity = 0;
      continue;
    }

    if (buffer.length() < 32 && isPrintableIpChar(value))
    {
      buffer += value;
    }
    else if (buffer.length() < 32 && value == ' ')
    {
      continue;
    }

    lastActivity = millis();
  }

  if (buffer.length() >= 7 && lastActivity > 0 && millis() - lastActivity >= 150)
  {
    processSerialLine(buffer);
    buffer = "";
    lastActivity = 0;
  }
}

//=====================================================
// WIFI — conexion con credenciales guardadas o predeterminadas
//=====================================================

bool connectWifi()
{
  if (WiFi.status() == WL_CONNECTED)
  {
    return true;
  }

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);

  // 1) Intentar credenciales guardadas en EEPROM
  for (int i = 0; i < MAX_CREDENTIALS; i++)
  {
    if (!credentials[i].valid) continue;

    Serial.printf("Conectando a red guardada: %s\n", credentials[i].ssid);

    if (credentials[i].password[0] == '\0') {
      WiFi.begin(credentials[i].ssid);
    } else {
      WiFi.begin(credentials[i].ssid, credentials[i].password);
    }

    unsigned long start = millis();
    while (millis() - start < 10000)
    {
      wl_status_t st = WiFi.status();
      if (st == WL_CONNECTED)
      {
        Serial.printf("WiFi conectado. IP: %s\n", WiFi.localIP().toString().c_str());
        return true;
      }
      if (st == WL_CONNECT_FAILED || st == WL_NO_SSID_AVAIL) break;
      delay(200);
    }
    WiFi.disconnect();
    delay(200);
  }

  // 2) Respaldo: credenciales hardcodeadas
  Serial.println("Probando credenciales predeterminadas...");

  if (wifiRequiresPassword)
  {
    WiFi.begin(ssid, password);
    Serial.println("Conectando a WiFi con contraseña...");
  }
  else
  {
    WiFi.begin(ssid);
    Serial.println("Conectando a WiFi abierta...");
  }

  unsigned long start = millis();
  while (millis() - start < 15000)
  {
    wl_status_t status = WiFi.status();

    if (status == WL_CONNECTED)
    {
      Serial.printf("WiFi conectado. IP: %s\n", WiFi.localIP().toString().c_str());
      return true;
    }

    if (status == WL_CONNECT_FAILED || status == WL_NO_SSID_AVAIL)
    {
      Serial.printf("Error al conectar a WiFi. Estado: %d\n", status);
      return false;
    }

    delay(200);
  }

  Serial.println("No se pudo obtener IP del WiFi en 15 s");
  return false;
}

bool reconnectMqtt()
{
  if (WiFi.status() != WL_CONNECTED)
  {
    return false;
  }

  if (client.connected())
  {
    return true;
  }

  String clientId = "esp32-rfid-" + String(ESP_ID) + "-" + String((uint32_t)ESP.getEfuseMac(), HEX);

  Serial.printf("MQTT: intentando conectar a %s:%d con clientId %s\n",
                mqttServerIp.toString().c_str(),
                mqtt_port,
                clientId.c_str());

  String willPayload = "{\"esp\":" + String(ESP_ID) + ",\"connected\":false}";
  bool ok = client.connect(
      clientId.c_str(),
      esp_status_topic,
      1,
      true,
      willPayload.c_str());

  if (ok)
  {
    Serial.println("MQTT: conectado al broker");
    publishEspStatus(true);
  }
  else
  {
    Serial.printf("MQTT: fallo de conexion. Estado: %d\n", client.state());
  }

  return ok;
}

void publishEspStatus(bool connected)
{
  if (!client.connected())
  {
    return;
  }

  String payload = "{";
  payload += "\"esp\": " + String(ESP_ID) + ",";
  payload += "\"connected\": " + String(connected ? "true" : "false");
  payload += "}";

  client.publish(esp_status_topic, payload.c_str(), true);
}

//=====================================================
// RESET RFID
//=====================================================

void resetReader(uint8_t index)
{
  for (uint8_t i = 0; i < NUM_READERS; i++)
  {
    digitalWrite(RFID_SS[i], HIGH);
  }

  digitalWrite(RFID_RST[index], LOW);
  delay(50);

  digitalWrite(RFID_RST[index], HIGH);
  delay(50);

  readers[index].PCD_Init();

  Serial.printf(
    "RFID %d reiniciado\n",
    index + 1
  );
}

//=====================================================
// COMPROBAR SI EL LECTOR RESPONDE
//=====================================================

bool readerAlive(uint8_t index)
{
  byte version =
      readers[index].PCD_ReadRegister(
          MFRC522::VersionReg);

  if (version == 0x91 || version == 0x92 || version == 0x88 || version == 0xB2)
  {
    return true;
  }

  Serial.printf(
      "RFID %d ERROR VersionReg=0x%02X\n",
      index + 1,
      version);

  return false;
}

//=====================================================
// LECTURA DE UN SENSOR
//=====================================================

void pollReader(uint8_t index)
{
  if (!readerAlive(index))
  {
    resetReader(index);
    return;
  }

  MFRC522 &reader = readers[index];

  //=========================================
  // NO HAY TARJETA REGISTRADA
  //=========================================

  if (!cardPresent[index])
  {
    if (reader.PICC_IsNewCardPresent() &&
        reader.PICC_ReadCardSerial())
    {
      String uid = uidToString(reader);

      cardPresent[index] = true;
      lastUid[index] = uid;

      publishCardState(index, uid, true);

      reader.PICC_HaltA();
      reader.PCD_StopCrypto1();
    }

    return;
  }

  //=========================================
  // YA HABIA UNA TARJETA
  //=========================================

  byte atqa[2];
  byte atqaSize = sizeof(atqa);

  MFRC522::StatusCode status =
      reader.PICC_WakeupA(
          atqa,
          &atqaSize);

  if (status != MFRC522::STATUS_OK ||
      !reader.PICC_ReadCardSerial())
  {
    publishCardState(
        index,
        lastUid[index],
        false);

    cardPresent[index] = false;
    lastUid[index] = "";

    reader.PCD_StopCrypto1();

    return;
  }

  String uid = uidToString(reader);

  if (uid != lastUid[index])
  {
    publishCardState(
        index,
        lastUid[index],
        false);

    publishCardState(
        index,
        uid,
        true);

    lastUid[index] = uid;
  }

  reader.PICC_HaltA();
  reader.PCD_StopCrypto1();
}

//=====================================================
// SETUP
//=====================================================

void setup()
{
  pinMode(LED_PIN, OUTPUT);

  Serial.begin(115200);

  EEPROM.begin(EEPROM_SIZE);
  loadBrokerIpFromEEPROM();
  loadCredentials();
  printStoredCredentials();

  if (!loadBrokerIpFromEEPROM())
  {
    saveBrokerIpToEEPROM(mqttServerIp);
    Serial.printf(
        "Guardando IP del broker en EEPROM: %s\n",
        mqttServerIp.toString().c_str());
  }

  client.setServer(mqttServerIp, mqtt_port);

  delay(1000);

  SPI.begin(18, 19, 23);

  for (uint8_t i = 0; i < NUM_READERS; i++)
  {
    pinMode(RFID_SS[i], OUTPUT);
    digitalWrite(RFID_SS[i], HIGH);
  }

  for (uint8_t i = 0; i < NUM_READERS; i++)
  {
    pinMode(RFID_RST[i], OUTPUT);

    digitalWrite(
        RFID_RST[i],
        HIGH);

    delay(50);

    readers[i].PCD_Init();

    delay(50);

    byte version =
        readers[i].PCD_ReadRegister(
            MFRC522::VersionReg);

    Serial.printf(
        "RFID %d VersionReg = 0x%02X\n",
        i + 1,
        version);
  }

  if (connectWifi())
  {
    if (reconnectMqtt())
    {
      publishTelemetry(
        "{\"tag\": \"status\",\"esp\": " + String(ESP_ID) + ",\"message\": \"Sistema inicializado\"}");
    }
  }
  else
  {
    Serial.println("\n[ERROR] No se pudo conectar a WiFi — iniciando modo AP");
    startAPMode();
  }
}

//=====================================================
// LOOP
//=====================================================

void loop()
{
  //──────────────────────────────────────────────
  // MODO AP: atender portal cautivo y parpadear LED
  //──────────────────────────────────────────────
  if (apMode) {
    server.handleClient();

    static unsigned long lastBlink = 0;
    static bool ledState = false;
    unsigned long now = millis();

    if (now - lastBlink >= 200) {
      lastBlink = now;
      ledState = !ledState;
      digitalWrite(LED_PIN, ledState);
    }

    // Si es modo solo-broker, intentar conectar al broker cada 5 s.
    // Si logra conectarse, salir del portal cautivo y continuar normalmente.
    if (apOnlyBroker && WiFi.status() == WL_CONNECTED) {
      static unsigned long lastMqttTry = 0;
      if (now - lastMqttTry >= 5000) {
        lastMqttTry = now;
        if (reconnectMqtt()) {
          Serial.println("[MQTT] Conectado desde portal — saliendo del modo AP");
          apMode = false;
          apOnlyBroker = false;
          mqttFailCount = 0;
          server.stop();
          WiFi.mode(WIFI_STA);
          client.loop();
        }
      }
    }
    return;
  }

  //──────────────────────────────────────────────
  // Modo normal: funcionamiento original
  //──────────────────────────────────────────────

  static uint8_t activeReader = 0;

  static unsigned long lastBlink = 0;
  static bool ledState = false;

  if (WiFi.status() != WL_CONNECTED)
  {
    if (millis() - lastWifiAttempt >= 10000)
    {
      lastWifiAttempt = millis();
      connectWifi();
    }
  }

  if (!client.connected() && WiFi.status() == WL_CONNECTED)
  {
    if (millis() - lastMqttAttempt >= 5000)
    {
      lastMqttAttempt = millis();
      if (!reconnectMqtt())
      {
        mqttFailCount++;
        Serial.printf("[MQTT] Fallo %d/%d\n", mqttFailCount, MQTT_MAX_FAILS);
        if (mqttFailCount >= MQTT_MAX_FAILS)
        {
          Serial.println("\n[ERROR] No se pudo conectar al broker tras varios intentos");
          Serial.println("    Activando modo AP para cambiar la IP del broker...");
          startAPMode(true);
          return;
        }
      }
      else
      {
        mqttFailCount = 0;
      }
    }
  }

  client.loop();

  unsigned long nowStatus = millis();
  if (nowStatus - lastEspStatusPublish >= 30000)
  {
    lastEspStatusPublish = nowStatus;
    publishEspStatus(true);
  }

  pollSerialCommands(serial0Buffer);

  pollReader(activeReader);

  activeReader++;

  if (activeReader >= NUM_READERS)
  {
    activeReader = 0;
  }

  unsigned long now = millis();

  if (now - lastBlink >= 500)
  {
    lastBlink = now;

    ledState = !ledState;

    digitalWrite(
        LED_PIN,
        ledState);
  }

  delay(5);
}
