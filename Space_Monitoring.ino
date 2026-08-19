#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>
#include <Adafruit_BMP280.h>

LiquidCrystal_I2C lcd(0x27, 16, 2);  // Change to 0x3F if your LCD uses that address

#define DHTPIN 2     // D4 (GPIO2)
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

Adafruit_BMP280 bmp; // I2C

#define VIB_PIN 14   // D5 (GPIO14)
#define BUZZER_PIN 12  // D6 (GPIO12)

const char* ssid = "Space";
const char* password = "12345678";

ESP8266WebServer server(80);

float tempDHT = 0, hum = 0, press = 0, alt = 0, tempBMP = 0;
int vib = 0;
bool buzzerActive = false;

String ipAddress = "Not connected";  // Will store IP after connection

unsigned long lastIPDisplay = 0;
const unsigned long ipShowInterval = 12000;   // Show IP every 12 seconds
const unsigned long ipShowDuration = 3000;    // Show for 3 seconds
bool showingIP = false;

void handleRoot() {
  String vibStatus = (vib ? "Detected ⚠️" : "Stable");
  String buzzerStatus = (buzzerActive ? "Alert Sound ON" : "Silent");

  String html = "<!DOCTYPE html><html><head><title>Aerospace Monitor</title>"
                "<meta http-equiv='refresh' content='5'>"
                "<style>body{background-image:url('https://marketplace.canva.com/EAFK93mVurI/1/0/1600w/canva-colorful-illustration-galaxy-desktop-wallpaper-XY3nugZSkII.jpg');"
                "background-size:cover;color:white;font-family:Arial;text-align:center;padding:20px;}"
                "h1{color:#FFD700;} .data{font-size:20px; background:rgba(0,0,0,0.7); padding:15px; border-radius:10px; max-width:500px; margin:20px auto;}</style></head>"
                "<body><h1>Aerospace Monitoring Dashboard</h1><div class='data'>"
                "<p>Temperature (DHT): " + String(tempDHT) + " °C</p>"
                "<p>Humidity: " + String(hum) + " %</p>"
                "<p>Temperature (BMP): " + String(tempBMP) + " °C</p>"
                "<p>Pressure: " + String(press) + " hPa</p>"
                "<p>Approx. Altitude: " + String(alt) + " m</p>"
                "<p>Vibration: " + vibStatus + "</p>"
                "<p>Buzzer: " + buzzerStatus + "</p>"
                "<p>Device IP: " + ipAddress + "</p>"   // Also added to webpage for convenience
                "</div></body></html>";
  server.send(200, "text/html", html);
}

void setup() {
  Serial.begin(115200);
  pinMode(VIB_PIN, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Aerospace Monitor");
  lcd.setCursor(0, 1);
  lcd.print("Connecting WiFi..");

  dht.begin();

  if (!bmp.begin(0x76)) {  // Try 0x77 if no luck
    Serial.println(F("BMP280 not found!"));
    lcd.clear();
    lcd.print("BMP280 Error!");
    while (1);
  }
  bmp.setSampling(Adafruit_BMP280::MODE_NORMAL,
                  Adafruit_BMP280::SAMPLING_X2,
                  Adafruit_BMP280::SAMPLING_X16,
                  Adafruit_BMP280::FILTER_X16,
                  Adafruit_BMP280::STANDBY_MS_500);

  WiFi.begin(ssid, password);

  unsigned long startAttemptTime = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startAttemptTime < 15000) {
    delay(500);
    Serial.print(".");
    lcd.setCursor(0, 1);
    lcd.print("Connecting");
    lcd.print((millis() / 500) % 4 ? "." : "   ");  // Blinking dots
  }

  if (WiFi.status() == WL_CONNECTED) {
    ipAddress = WiFi.localIP().toString();
    Serial.println("\nConnected! IP: " + ipAddress);

    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Connected!");
    lcd.setCursor(0, 1);
    lcd.print("IP: " + ipAddress);

    // Scroll long IPs if needed (most home IPs fit, but good practice)
    if (ipAddress.length() > 13) {
      for (int pos = 0; pos < ipAddress.length() - 13; pos++) {
        lcd.setCursor(4, 1);
        lcd.print(ipAddress.substring(pos, pos + 13));
        delay(300);
      }
    }
    delay(4000);  // Let user see IP for a bit
  } else {
    lcd.clear();
    lcd.print("WiFi Failed!");
    ipAddress = "No WiFi";
    while (1);  // Halt or handle retry
  }

  server.on("/", handleRoot);
  server.begin();

  lcd.clear();  // Ready for normal display
}

void loop() {
  server.handleClient();

  // Read sensors
  hum     = dht.readHumidity();
  tempDHT = dht.readTemperature();
  tempBMP = bmp.readTemperature();
  press   = bmp.readPressure() / 100.0F;
  alt     = bmp.readAltitude(1013.25);
  vib     = digitalRead(VIB_PIN);

  // Buzzer logic
  if (vib == HIGH) {
    if (!buzzerActive) {
      digitalWrite(BUZZER_PIN, HIGH);
      buzzerActive = true;
      Serial.println("Vibration → Buzzer ON");
    }
  } else {
    if (buzzerActive) {
      digitalWrite(BUZZER_PIN, LOW);
      buzzerActive = false;
      Serial.println("Vibration cleared → Buzzer OFF");
    }
  }

  // Decide what to show on LCD
  unsigned long now = millis();

  if (now - lastIPDisplay >= ipShowInterval) {
    showingIP = true;
    lastIPDisplay = now;
  }

  lcd.clear();

  if (showingIP && (now - lastIPDisplay < ipShowDuration)) {
    // Show IP temporarily
    lcd.setCursor(0, 0);
    lcd.print("Device IP Addr:");
    lcd.setCursor(0, 1);
    lcd.print(ipAddress);
  } else {
    showingIP = false;
    // Normal sensor display
    lcd.setCursor(0, 0);
    lcd.print("T:");
    lcd.print(tempDHT, 1);
    lcd.print("C H:");
    lcd.print(hum, 0);
    lcd.print("%");

    lcd.setCursor(0, 1);
    lcd.print("P:");
    lcd.print(press, 0);
    lcd.print(" V:");
    lcd.print(vib ? "YES" : "NO");
    if (vib) lcd.print(" BUZ!");
  }

  delay(1500);  // Refresh rate – balance between responsiveness and LCD flicker
}