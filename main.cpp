#include <Arduino.h>
#include <U8g2lib.h>
#include <Wire.h>
#include <ESP32Servo.h>
#include <WiFi.h>
#include <WiFiMulti.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <time.h>

// ==========================================
// 1. WI-FI & API CONFIGURATION (Placeholders)
// ==========================================
const char* WIFI_1_SSID = "YOUR_PRIMARY_WIFI_SSID";
const char* WIFI_1_PASS = "YOUR_PRIMARY_WIFI_PASSWORD";

const char* WIFI_2_SSID = "YOUR_BACKUP_WIFI_SSID";
const char* WIFI_2_PASS = "YOUR_BACKUP_WIFI_PASSWORD";

// Webhook / Messaging API Configuration
String API_RECIPIENT = "YOUR_RECIPIENT_ID"; 
String API_KEY       = "YOUR_API_KEY";
String ALERT_MESSAGE = "Status%20Alert%3A%20Button%20Triggered";

// Reference Milestone Date (Example: Project Start Date)
const int START_YEAR  = 2025;
const int START_MONTH = 1;
const int START_DAY   = 1;

// NTP Time Configuration (UTC+3)
const char* ntpServer = "pool.ntp.org";
const long  gmtOffset_sec = 3 * 3600;
const int   daylightOffset_sec = 0;

// ==========================================
// HARDWARE PIN DEFINITIONS
// ==========================================
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, /* reset=*/ U8X8_PIN_NONE);
Servo indicatorServo;
WiFiMulti wifiMulti;

const int BTN_MODE_1 = 16; // Audio-Visual & Servo Demo
const int BTN_MODE_2 = 17; // HTTPS Webhook Alert Trigger
const int BTN_MODE_3 = 15; // NTP Elapsed Time Counter
const int BTN_MODE_4 = 25; // Quick Desk Status Cycler

const int SERVO_PIN  = 18;
const int BUZZER_PIN = 19;

const int ledPins[] = {23, 4, 5, 13, 12, 14, 27, 26};
const int numLeds = sizeof(ledPins) / sizeof(ledPins[0]);

const char* statusNotes[] = {
  "System Online",
  "Focus Mode: Active",
  "Deep Work Session",
  "Available for Chat",
  "Building & Testing...",
  "Standby Mode",
  "Network Connected",
  "All Systems Nominal"
};
const int numNotes = sizeof(statusNotes) / sizeof(statusNotes[0]);
int currentNoteIdx = 0;

// Demo Melody Frequencies & Durations
int melody[] = {
  262, 262, 294, 262, 349, 330,
  262, 262, 294, 262, 392, 349,
  262, 262, 523, 440, 349, 330, 294,
  466, 466, 440, 349, 392, 349
};
int noteDurations[] = {
  4, 4, 2, 2, 2, 1,
  4, 4, 2, 2, 2, 1,
  4, 4, 2, 2, 2, 2, 1,
  4, 4, 2, 2, 2, 1
};
const int totalNotes = sizeof(melody) / sizeof(int);

// Operating Modes:
// 0 = Idle Animation
// 1 = Audio-Visual & Servo Demo
// 2 = HTTPS API Webhook Trigger
// 3 = NTP Elapsed Time Tracker
// 4 = Status Message Board
int currentMode = 0;
bool isMusicPlaying = false;
int currentNote = 0;
unsigned long stepStartTime = 0;
int currentStepDuration = 0;
int animStep = 0;
unsigned long lastButtonTime = 0;

void setAllLeds(bool state) {
  for (int i = 0; i < numLeds; i++) {
    digitalWrite(ledPins[i], state ? HIGH : LOW);
  }
}

void drawCenteredStr(int y, const char* text) {
  int w = u8g2.getStrWidth(text);
  int x = (128 - w) / 2;
  if (x < 0) x = 0;
  u8g2.drawStr(x, y, text);
}

void syncLedsWithNote(int freq, int noteIndex) {
  setAllLeds(false);
  int level = map(constrain(freq, 260, 525), 260, 525, 2, numLeds);

  if (noteIndex % 2 == 0) {
    for (int i = 0; i < level; i++) {
      digitalWrite(ledPins[i], HIGH);
    }
  } else {
    for (int i = 0; i < level; i++) {
      digitalWrite(ledPins[numLeds - 1 - i], HIGH);
    }
  }
}

void drawIndicatorIcon(int x, int y, int size) {
  u8g2.drawCircle(x, y, size);
  u8g2.drawDisc(x, y, size / 2);
}

void drawMainScreen(int iconSize, const char* topText, const char* bottomText) {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x10_tr);
  drawCenteredStr(11, topText);
  drawIndicatorIcon(64, 34, iconSize);
  drawCenteredStr(60, bottomText);
  u8g2.sendBuffer();
}

void drawIdleAnimation(int frame) {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x10_tr);
  drawCenteredStr(11, "ESP32 IoT Hub");

  int groundY = 61;
  u8g2.drawLine(10, groundY + 1, 118, groundY + 1);

  int phase = frame % 28;
  setAllLeds(false);

  if (phase < 15) {
    int pos = map(phase, 0, 14, 16, 112);
    u8g2.drawBox(pos - 4, groundY - 8, 8, 8);

    int ledIdx = map(phase, 0, 14, 0, numLeds - 1);
    digitalWrite(ledPins[ledIdx], HIGH);
  } else {
    int pulse = (phase % 2 == 0) ? 10 : 6;
    drawIndicatorIcon(64, 36, pulse);

    if (phase % 2 == 0) {
      setAllLeds(true);
    } else {
      digitalWrite(ledPins[(numLeds / 2) - 1], HIGH);
      digitalWrite(ledPins[numLeds / 2], HIGH);
    }
  }

  u8g2.sendBuffer();
}

// ==========================================
// NTP ELAPSED TIME CALCULATION
// ==========================================
int daysInMonth(int year, int month) {
  if (month == 2) {
    bool isLeap = (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
    return isLeap ? 29 : 28;
  }
  if (month == 4 || month == 6 || month == 9 || month == 11) return 30;
  return 31;
}

void drawElapsedTimeTracker() {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x10_tr);
  drawCenteredStr(11, "Uptime / Milestone");

  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    drawIndicatorIcon(64, 32, 7);
    drawCenteredStr(56, "Syncing NTP...");
    u8g2.sendBuffer();
    return;
  }

  int curYear  = timeinfo.tm_year + 1900;
  int curMonth = timeinfo.tm_mon + 1;
  int curDay   = timeinfo.tm_mday;

  int years  = curYear - START_YEAR;
  int months = curMonth - START_MONTH;
  int days   = curDay - START_DAY;

  if (days < 0) {
    months--;
    int prevMonth = (curMonth == 1) ? 12 : curMonth - 1;
    int prevYear  = (curMonth == 1) ? curYear - 1 : curYear;
    days += daysInMonth(prevYear, prevMonth);
  }
  if (months < 0) {
    years--;
    months += 12;
  }

  struct tm startTm = {0};
  startTm.tm_year = START_YEAR - 1900;
  startTm.tm_mon  = START_MONTH - 1;
  startTm.tm_mday = START_DAY;
  time_t startEpoch = mktime(&startTm);
  time_t nowEpoch   = mktime(&timeinfo);
  long totalDays    = (long)difftime(nowEpoch, startEpoch) / 86400;

  char durationStr[32];
  snprintf(durationStr, sizeof(durationStr), "%dY %dM %dD", years, months, days);

  char totalStr[32];
  snprintf(totalStr, sizeof(totalStr), "(Total: %ld Days)", totalDays);

  drawIndicatorIcon(64, 27, 6);
  drawCenteredStr(46, durationStr);
  drawCenteredStr(60, totalStr);
  u8g2.sendBuffer();

  setAllLeds(false);
  digitalWrite(ledPins[2], HIGH);
  digitalWrite(ledPins[3], HIGH);
  digitalWrite(ledPins[4], HIGH);
  digitalWrite(ledPins[5], HIGH);
}

// ==========================================
// HTTPS WEBHOOK NOTIFICATION TRIGGER
// ==========================================
void triggerWebhookAlert() {
  drawMainScreen(10, "Sending Webhook...", "Please Wait");

  for (int i = 0; i < numLeds; i++) {
    setAllLeds(false);
    digitalWrite(ledPins[i], HIGH);
    delay(40);
  }
  setAllLeds(true);

  if (WiFi.status() != WL_CONNECTED) {
    drawMainScreen(8, "Reconnecting Wi-Fi...", "Wait");
    int retry = 0;
    while (wifiMulti.run() != WL_CONNECTED && retry < 15) {
      delay(400);
      retry++;
    }
  }

  if (WiFi.status() != WL_CONNECTED) {
    drawMainScreen(6, "Error: No Wi-Fi", "Connection Failed");
    tone(BUZZER_PIN, 300, 250); delay(270);
    noTone(BUZZER_PIN);
    delay(1500);
    setAllLeds(false);
    currentMode = 0;
    return;
  }

  bool sentSuccess = false;
  int lastHttpCode = 0;

  WiFiClientSecure client;
  client.setInsecure(); // Note: Replace with root CA cert for production
  client.setTimeout(15000);

  HTTPClient http;
  http.setTimeout(15000);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);

  String url = "https://api.textmebot.com/send.php?recipient=" + API_RECIPIENT +
               "&apikey=" + API_KEY +
               "&text=" + ALERT_MESSAGE;

  if (http.begin(client, url)) {
    lastHttpCode = http.GET();
    String response = http.getString();

    if (lastHttpCode == 200 || lastHttpCode == 201) {
      if (response.indexOf("Error") == -1 && response.indexOf("error") == -1) {
        sentSuccess = true;
      } else {
        lastHttpCode = -99;
      }
    }
    http.end();
  } else {
    lastHttpCode = -100;
  }

  if (sentSuccess) {
    drawMainScreen(14, "Alert Delivered!", "HTTP 200 OK");
    tone(BUZZER_PIN, 587, 120); delay(140);
    tone(BUZZER_PIN, 784, 180); delay(200);
    noTone(BUZZER_PIN);
  } else {
    char errStr[32];
    if (lastHttpCode == -99) {
      snprintf(errStr, sizeof(errStr), "API/Payload Error");
    } else {
      snprintf(errStr, sizeof(errStr), "HTTP Error: %d", lastHttpCode);
    }
    drawMainScreen(6, "Delivery Failed", errStr);
    tone(BUZZER_PIN, 300, 250); delay(270);
    noTone(BUZZER_PIN);
    delay(1500);
  }

  for (int i = numLeds - 1; i >= 0; i--) {
    setAllLeds(false);
    digitalWrite(ledPins[i], HIGH);
    delay(45);
  }

  delay(800);
  setAllLeds(false);
  currentMode = 0;
}

void drawStatusScreen() {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x10_tr);
  drawCenteredStr(11, "Current Status");
  drawIndicatorIcon(64, 30, 8);
  drawCenteredStr(56, statusNotes[currentNoteIdx]);
  u8g2.sendBuffer();

  setAllLeds(false);
  int pair = currentNoteIdx % (numLeds / 2);
  digitalWrite(ledPins[pair], HIGH);
  digitalWrite(ledPins[numLeds - 1 - pair], HIGH);
}

void stopServoAndSound() {
  noTone(BUZZER_PIN);
  isMusicPlaying = false;
  indicatorServo.write(90);
  delay(150);
  indicatorServo.detach();
}

void switchMode(int newMode) {
  stopServoAndSound();
  setAllLeds(false);
  stepStartTime = 0;
  animStep = 0;

  if (newMode == 1) {
    if (currentMode == 1) {
      currentMode = 0;
      return;
    }
    currentMode = 1;
    isMusicPlaying = true;
    currentNote = 0;
    indicatorServo.attach(SERVO_PIN);
  } else if (newMode == 2) {
    triggerWebhookAlert();
  } else if (newMode == 3) {
    if (currentMode == 3) {
      currentMode = 0;
      return;
    }
    currentMode = 3;
    drawElapsedTimeTracker();
  } else if (newMode == 4) {
    currentMode = 4;
    currentNoteIdx = (currentNoteIdx + 1) % numNotes;
    drawStatusScreen();
  }
}

void checkButtons() {
  unsigned long now = millis();
  if (now - lastButtonTime < 220) return;

  if (digitalRead(BTN_MODE_1) == LOW)      { lastButtonTime = now; switchMode(1); }
  else if (digitalRead(BTN_MODE_2) == LOW) { lastButtonTime = now; switchMode(2); }
  else if (digitalRead(BTN_MODE_3) == LOW) { lastButtonTime = now; switchMode(3); }
  else if (digitalRead(BTN_MODE_4) == LOW) { lastButtonTime = now; switchMode(4); }
}

void connectWiFiAndTime() {
  drawMainScreen(8, "Scanning Wi-Fi...", "AP1 / AP2");
  WiFi.mode(WIFI_STA);

  wifiMulti.addAP(WIFI_1_SSID, WIFI_1_PASS);
  wifiMulti.addAP(WIFI_2_SSID, WIFI_2_PASS);

  int retry = 0;
  while (wifiMulti.run() != WL_CONNECTED && retry < 25) {
    delay(500);
    retry++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    String connectedSSID = WiFi.SSID();
    drawMainScreen(11, "Connected:", connectedSSID.c_str());
    configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
    struct tm timeinfo;
    getLocalTime(&timeinfo, 5000);
    delay(800);
  } else {
    drawMainScreen(6, "No Wi-Fi Found", "Offline Mode");
    delay(1200);
  }
}

void setup() {
  pinMode(BTN_MODE_1, INPUT_PULLUP);
  pinMode(BTN_MODE_2, INPUT_PULLUP);
  pinMode(BTN_MODE_3, INPUT_PULLUP);
  pinMode(BTN_MODE_4, INPUT_PULLUP);
  pinMode(BUZZER_PIN, OUTPUT);

  for (int i = 0; i < numLeds; i++) {
    pinMode(ledPins[i], OUTPUT);
  }

  u8g2.begin();
  u8g2.setContrast(255);

  indicatorServo.attach(SERVO_PIN);
  indicatorServo.write(90);
  delay(150);
  indicatorServo.detach();

  connectWiFiAndTime();
  currentMode = 0;
}

void loop() {
  checkButtons();
  unsigned long now = millis();

  // MODE 0: Idle Matrix Animation
  if (currentMode == 0) {
    if (stepStartTime == 0 || (now - stepStartTime >= 130)) {
      stepStartTime = now;
      drawIdleAnimation(animStep);
      animStep++;
    }
  }
  // MODE 1: Audio-Visual Synthesizer & Servo Demo
  else if (currentMode == 1) {
    if (isMusicPlaying) {
      if (stepStartTime == 0 || (now - stepStartTime >= (unsigned long)(currentStepDuration * 1.15))) {
        noTone(BUZZER_PIN);
        if (currentNote >= totalNotes) {
          isMusicPlaying = false;
          stepStartTime = 0;
          return;
        }
        currentStepDuration = 1000 / noteDurations[currentNote];
        stepStartTime = now;

        syncLedsWithNote(melody[currentNote], currentNote);

        int offset = (melody[currentNote] >= 392) ? 45 : 30;
        indicatorServo.write((currentNote % 2 == 0) ? (90 - offset) : (90 + offset));
        drawMainScreen((currentNote % 2 == 0) ? 13 : 9, "Audio-Visual", "Sync Active");

        tone(BUZZER_PIN, melody[currentNote], currentStepDuration);
        currentNote++;
      }
    } else {
      if (stepStartTime == 0 || (now - stepStartTime >= 280)) {
        stepStartTime = now;
        bool beat = (animStep % 2 == 0);
        drawMainScreen(beat ? 13 : 9, "Standby Pulse", "Mode 1 Active");

        setAllLeds(false);
        int pair = animStep % (numLeds / 2);
        digitalWrite(ledPins[pair], HIGH);
        digitalWrite(ledPins[numLeds - 1 - pair], HIGH);

        indicatorServo.write(beat ? 65 : 115);
        animStep++;
      }
    }
  }
}
