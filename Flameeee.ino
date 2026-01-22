#include <WiFi.h>
#include <esp_now.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// === Pin definitions ===
#define FLAME_SENSOR_DIGITAL 32
#define FLAME_SENSOR_ANALOG 34
#define BUZZER 25
#define LED 26

// === LCD setup (I²C address may be 0x27 or 0x3F, adjust if needed) ===
LiquidCrystal_I2C lcd(0x27, 16, 2);

bool localAlarm = false;
bool remoteAlarm = false;
unsigned long remoteAlarmStart = 0;
const unsigned long ALARM_DURATION = 3000; // 3 seconds for remote alarms

String currentAlarm = ""; // Track which alarm is active

// === Peers ===
uint8_t peers[][6] = {
  {0xD4, 0xE9, 0xF4, 0xE2, 0x04, 0x80},   // WATER node
  {0xD4, 0xE9, 0xF4, 0xE3, 0x07, 0x88}    // QUAKE node
};

struct struct_message { char msg[32]; };

// === ESP-NOW receive callback ===
void onReceive(const esp_now_recv_info_t *info, const uint8_t *incomingData, int len) {
  struct_message incomingMessage;
  memcpy(&incomingMessage, incomingData, sizeof(incomingMessage));
  String msg = String(incomingMessage.msg);
  Serial.print("Received message: ");
  Serial.println(msg);

  if (msg == "WATER") {
    currentAlarm = "FLOOD";
    remoteAlarm = true;
    remoteAlarmStart = millis();
  } else if (msg == "QUAKE") {
    currentAlarm = "EARTHQUAKE";
    remoteAlarm = true;
    remoteAlarmStart = millis();
  }
}

// === Add peers ===
void addPeers() {
  for (int i = 0; i < sizeof(peers)/6; i++) {
    esp_now_peer_info_t peerInfo = {};
    memcpy(peerInfo.peer_addr, peers[i], 6);
    peerInfo.channel = 0;
    peerInfo.encrypt = false;
    esp_now_add_peer(&peerInfo);
  }
}

// === Send message to all peers ===
void sendMessage(const char* message) {
  struct_message msg;
  strcpy(msg.msg, message);
  for (int i = 0; i < sizeof(peers)/6; i++) {
    esp_now_send(peers[i], (uint8_t *)&msg, sizeof(msg));
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(FLAME_SENSOR_DIGITAL, INPUT);
  pinMode(BUZZER, OUTPUT);
  pinMode(LED, OUTPUT);

  // LCD init
  Wire.begin(21, 22); // SDA=21, SCL=22
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("System Ready");

  WiFi.mode(WIFI_STA);
  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW init failed");
    return;
  }

  esp_now_register_recv_cb(onReceive);
  addPeers();
}

void loop() {
  int flameDigital = digitalRead(FLAME_SENSOR_DIGITAL);
  int flameAnalog = analogRead(FLAME_SENSOR_ANALOG);

  Serial.print("Flame Digital: "); Serial.print(flameDigital);
  Serial.print(" | Flame Analog: "); Serial.println(flameAnalog);

  // Local flame detection
  if (flameDigital == LOW || flameAnalog < 2000) {
    Serial.println("🔥 FIRE detected locally! Sending alarm...");
    sendMessage("FIRE");
    localAlarm = true;
    currentAlarm = "FIRE";
  } else {
    localAlarm = false;
  }

  // Check if remote alarm expired
  if (remoteAlarm && (millis() - remoteAlarmStart >= ALARM_DURATION)) {
    remoteAlarm = false;
    currentAlarm = "";
  }

  // Alarm ON if local or remote triggered
  if (localAlarm || remoteAlarm) {
    digitalWrite(BUZZER, HIGH);
    digitalWrite(LED, HIGH);

    // === LCD display alarm type ===
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("ALERT:");
    lcd.setCursor(0, 1);
    lcd.print(currentAlarm);
  } else {
    digitalWrite(BUZZER, LOW);
    digitalWrite(LED, LOW);

    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("System Normal");
  }

  delay(200);
}