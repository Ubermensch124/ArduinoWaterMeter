#include <ESP8266WiFi.h>
#include <time.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// --- Настройки сети ---
const char* ssid = "";
const char* password = "";
const char* host = "192.168.0.2"; // IP ESP с датчиком расхода

// --- Пины и параметры ---
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define BTN_PAUSE D6
#define BTN_RESET D7
#define PIR_PIN   D5  

// Калибровочный коэффициент (рассчитан по твоим тестам)
const float PULSE_PER_LITER = 370.5;

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// --- Переменные состояния ---
unsigned long lastPulses = 0;
float liters = 0.0;
bool paused = false;
bool isMotion = false;

unsigned long lastNetworkUpdate = 0; 
unsigned long lastMotionDetectedTime = 0; // Для "памяти" датчика движения

// ---------- ЧАСЫ МСК ----------
void setupTime() {
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
  setenv("TZ", "MSK-3MSD,M3.5.0/2,M10.5.0/3", 1);
  tzset();
}

// ---------- ОТРИСОВКА ЭКРАНА ----------
void draw() {
  display.clearDisplay();
  
  // Крупный шрифт для литров
  display.setTextSize(5);
  display.setTextColor(WHITE);
  char buf[10];
  dtostrf(liters, 4, 2, buf);
  display.setCursor(0, 10);
  display.print(buf);

  // Статусная строка внизу
  display.setTextSize(1);
  display.setCursor(0, 55);
  
  if (paused) {
    display.print("PAUSED ");
  } else {
    display.print("RUNNING ");
  }

  if (isMotion) {
    display.print("[ACTIVE]"); 
  } else {
    display.print("[IDLE]");
  }

  display.display();
}

// ---------- АВТО-СБРОС В 04:00 ----------
void checkAutoReset() {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) return;
  if (timeinfo.tm_hour == 4 && timeinfo.tm_min == 0) {
    liters = 0;
    draw();
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(BTN_PAUSE, INPUT_PULLUP);
  pinMode(BTN_RESET, INPUT_PULLUP);
  pinMode(PIR_PIN, INPUT); 

  Wire.begin(D2, D1);
  Wire.setClock(400000); // Ускоряем шину I2C

  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println(F("SSD1306 failed"));
    for(;;);
  }

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
  }

  setupTime();
  draw();
  Serial.println("\nSystem Ready");
}

void loop() {
  // 1. ОПРОС КНОПОК
  if (digitalRead(BTN_PAUSE) == LOW) {
    paused = !paused;
    draw();
    delay(300); // Антидребезг
  }

  if (digitalRead(BTN_RESET) == LOW) {
    liters = 0;
    draw();
    delay(300);
  }

  // 2. ЛОГИКА ДАТЧИКА ДВИЖЕНИЯ (PIR) С "ПАМЯТЬЮ"
  bool sensorReading = (digitalRead(PIR_PIN) == HIGH);
  
  if (sensorReading == HIGH) {
    lastMotionDetectedTime = millis(); // Обновляем время активности
    if (!isMotion) {
      isMotion = true;
      draw();
    }
  } else {
    // Если движения нет более 3 секунд, переходим в режим IDLE
    if (isMotion && (millis() - lastMotionDetectedTime > 3000)) {
      isMotion = false;
      draw();
    }
  }

  // 3. ПРОВЕРКА ВРЕМЕНИ ДЛЯ СБРОСА
  checkAutoReset();

  // 4. ЗАПРОС ДАННЫХ ПО СЕТИ (Раз в секунду)
  if (millis() - lastNetworkUpdate >= 1000) {
    lastNetworkUpdate = millis();

    WiFiClient client;
    client.setTimeout(500); // Чтобы не зависать при плохом сигнале

    if (client.connect(host, 80)) {
      unsigned long timeout = millis();
      while (client.available() == 0) {
        if (millis() - timeout > 500) {
          client.stop();
          return;
        }
      }

      String data = client.readStringUntil('\n');
      unsigned long currentPulses = data.toInt();

      // Считаем разницу в импульсах
      if (currentPulses >= lastPulses) {
        unsigned long deltaPulses = currentPulses - lastPulses;
        
        // Главное условие: считаем только если НЕ на паузе И ЕСТЬ движение
        if (deltaPulses > 0 && !paused && isMotion) {
          float deltaLiters = (float)deltaPulses / PULSE_PER_LITER;
          liters += deltaLiters;
          draw(); 
        }
      } 
      
      lastPulses = currentPulses; 
      client.stop();
    }
  }
}