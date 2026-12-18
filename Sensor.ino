#include <ESP8266WiFi.h>

const char* ssid = "";
const char* password = "";

WiFiServer server(80);

#define FLOW_PIN D5

// volatile обязателен для переменных, изменяемых в прерывании
volatile unsigned long totalPulses = 0; 

void IRAM_ATTR countPulse() {
  totalPulses++;
}

void setup() {
  Serial.begin(115200);

  pinMode(FLOW_PIN, INPUT_PULLUP); // Лучше использовать PULLUP для датчиков с открытым коллектором

  attachInterrupt(digitalPinToInterrupt(FLOW_PIN), countPulse, RISING);

  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
  }

  Serial.println("\nESP1 connected");
  Serial.println(WiFi.localIP());

  server.begin();
}

void loop() {
  WiFiClient client = server.available();

  if (client) {
    // Отправляем текущее количество импульсов
    client.println(totalPulses);
    
    // Даем микросекунду на отправку данных перед закрытием порта
    delay(1); 
    client.stop();
  }

  delay(100); // Немного снизил задержку для большей отзывчивости сервера
}