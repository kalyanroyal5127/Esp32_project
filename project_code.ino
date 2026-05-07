#include <SPI.h>
#include <MFRC522.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <ESP32Servo.h>
#include <WiFi.h>
#include <HTTPClient.h>

// -------- WIFI --------
const char* ssid = "kalyan";
const char* password = "87654321";

String GOOGLE_SCRIPT_URL = "https://script.google.com/macros/s/AKfycbwqofj4E56GEHVvUuBv0HLWNy-qsS6uLknGQyvLSXbPdzyeosa6e6wNB8tzK-wty9yP3w/exec";

// -------- PINS --------
#define SS_PIN 5
#define RST_PIN 22

#define RED_LED 4
#define YELLOW_LED 16
#define GREEN_LED 2

#define BUZZER 15
#define SERVO_PIN 13
#define IR_SENSOR 34

MFRC522 rfid(SS_PIN, RST_PIN);
LiquidCrystal_I2C lcd(0x27, 16, 2);
Servo gateServo;

// -------- BLINK --------
unsigned long previousMillis = 0;
const long interval = 500;
bool yellowState = LOW;
bool isIdle = true;

// -------- DUPLICATE --------
String lastUID = "";
unsigned long lastScanTime = 0;
const int blockTime = 5000;

// -------- USERS --------
String getName(String uid) {
  if (uid == "CD96A904") return "Amit";
  else if (uid == "B9059704") return "Sneha";
  else if (uid == "A5F99A02") return "Vikram";
  else if (uid == "E26F9804") return "Neha";
  else return "";
}

// -------- STATES --------
void setIdle() {
  isIdle = true;
  digitalWrite(RED_LED, HIGH);
  digitalWrite(GREEN_LED, LOW);
}

void setSuccess() {
  isIdle = false;
  digitalWrite(GREEN_LED, HIGH);
  digitalWrite(YELLOW_LED, LOW);
  digitalWrite(RED_LED, LOW);
}

void setError() {
  isIdle = false;
  digitalWrite(RED_LED, HIGH);
  digitalWrite(YELLOW_LED, LOW);
  digitalWrite(GREEN_LED, LOW);
}

// -------- BEEP --------
void beep() {
  digitalWrite(BUZZER, HIGH);
  delay(100);
  digitalWrite(BUZZER, LOW);
}

// -------- ERROR ALERT --------
void errorAlert() {
  for (int i = 0; i < 3; i++) {
    digitalWrite(RED_LED, HIGH);
    digitalWrite(BUZZER, HIGH);
    delay(150);

    digitalWrite(RED_LED, LOW);
    digitalWrite(BUZZER, LOW);
    delay(100);
  }
  digitalWrite(RED_LED, HIGH);
}

// -------- GOOGLE SHEETS --------
void sendToGoogleSheet(String uid, String name, String status) {
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;

    String url = GOOGLE_SCRIPT_URL + "?uid=" + uid +
                 "&name=" + name +
                 "&status=" + status;

    http.begin(url);
    http.GET();
    http.end();
  }
}

// -------- FAST CLOSE --------
void fastClose() {
  gateServo.write(100);   // close instantly
  delay(100);            // small delay for movement
}

// -------- FAST OPEN --------
void fastOpen() {
  gateServo.write(0);    // open instantly
  delay(100);
}

// -------- GATE --------
void openGate() {

  setSuccess();

  fastOpen();   // ⚡ instant open

  // wait for vehicle
  while (digitalRead(IR_SENSOR) == HIGH) {}
  while (digitalRead(IR_SENSOR) == LOW) {}

  fastClose();  // ⚡ fast close

  setIdle();
}

// -------- BLINK --------
void handleIdleBlink() {
  if (isIdle) {
    unsigned long currentMillis = millis();

    if (currentMillis - previousMillis >= interval) {
      previousMillis = currentMillis;
      yellowState = !yellowState;
      digitalWrite(YELLOW_LED, yellowState);
    }
  }
}

// -------- SETUP --------
void setup() {
  Serial.begin(115200);

  SPI.begin();
  rfid.PCD_Init();

  Wire.begin(21, 17);
  lcd.begin();
  lcd.backlight();

  pinMode(RED_LED, OUTPUT);
  pinMode(YELLOW_LED, OUTPUT);
  pinMode(GREEN_LED, OUTPUT);
  pinMode(BUZZER, OUTPUT);
  pinMode(IR_SENSOR, INPUT);

  gateServo.setPeriodHertz(50);
  gateServo.attach(SERVO_PIN, 500, 2400);
  gateServo.write(90);   // closed

  lcd.print("Connecting WiFi");

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
  }

  lcd.clear();
  lcd.print("Scan Card");

  setIdle();
}

// -------- LOOP --------
void loop() {

  handleIdleBlink();

  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial())
    return;

  String uid = "";
  for (byte i = 0; i < rfid.uid.size; i++) {
    if (rfid.uid.uidByte[i] < 0x10) uid += "0";
    uid += String(rfid.uid.uidByte[i], HEX);
  }
  uid.toUpperCase();

  String name = getName(uid);
  unsigned long currentTime = millis();

  // DUPLICATE
  if (uid == lastUID && (currentTime - lastScanTime < blockTime)) {
    setError();
    beep();

    lcd.clear();
    lcd.print("Wait...");

    sendToGoogleSheet(uid, name, "DUPLICATE");

    delay(1500);
    setIdle();
  }

  // DENIED
  else if (name == "") {
    setError();

    lcd.clear();
    lcd.print("Denied");

    errorAlert();

    sendToGoogleSheet(uid, "Unknown", "DENIED");

    delay(1500);
    setIdle();
  }

  // ALLOWED
  else {
    beep();

    lcd.clear();
    lcd.print("Welcome");
    lcd.setCursor(0, 1);
    lcd.print(name);

    sendToGoogleSheet(uid, name, "ALLOWED");

    openGate();

    lastUID = uid;
    lastScanTime = currentTime;
  }

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();

  delay(200);

  lcd.clear();
  lcd.print("Scan Card");
}