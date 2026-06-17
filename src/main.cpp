/**
 * System IoT - Zadanie Zaliczeniowe
 * Mikrokontroler łączy się z hotspotem, serwuje stronę WWW, 
 * udostępnia API (GET/POST) oraz komunikuje się z brokerem MQTT.
 */

#include <WiFi.h>
#include <WebServer.h>
#include <DHT.h>
#include <PubSubClient.h>

// --- KONFIGURACJA SIECI WI-FI (HOTSPOT) ---
const char* ssid = "POCOX7Pro";
const char* password = "MocneHaslo2232";

// --- KONFIGURACJA BROKERA MQTT ---
const char* mqtt_server = "test.mosquitto.org";
const char* client_id = "Patryk_ESP32_Final";

// Topiki MQTT
const char* topic_temp = "student/patryk/dht/temperature"; //temperatura
const char* topic_hum = "student/patryk/dht/humidity"; //wilgotnosc
const char* topic_led_status = "student/patryk/led/status"; //stan diody
const char* topic_led_set = "student/patryk/led/set"; // nasłuchujemy komend ON/OFF

// --- KONFIGURACJA SPRZĘTOWA ---
const int DHT_PIN = 15;
const int LED_PIN = 2;
DHT dht(DHT_PIN, DHT11);

// Inicjalizacja obiektów serwera WWW i klienta MQTT
WebServer server(80);
WiFiClient espClient;
PubSubClient client(espClient);

// Zmienne globalne do przechowywania stanu
int ledState = 0; // 0 = wyłączona, 1 = włączona
unsigned long ostatniWysyl = 0; // Zmienna do odmierzania czasu (zamiast funkcji delay)


// FUNKCJA CALLBACK - Odbieranie wiadomości MQTT
void callback(char* topic, byte* payload, unsigned int length) {
  String msg = "";
  // Konwersja odebranej tablicy bajtów na obiekt String
  for (int i = 0; i < length; i++) {
    msg += (char)payload[i];
  }
  Serial.println("MQTT Odebrano komende: " + msg);

  // Zmiana stanu diody na podstawie odebranej wiadomości
  if (msg == "ON") {
    ledState = 1;
    digitalWrite(LED_PIN, HIGH);
    client.publish(topic_led_status, "ON"); // Potwierdzenie zmiany
  } else if (msg == "OFF") {
    ledState = 0;
    digitalWrite(LED_PIN, LOW);
    client.publish(topic_led_status, "OFF"); // Potwierdzenie zmiany
  }
}


// ENDPOINTY HTTP
void handleRoot() {
  float temp = dht.readTemperature();
  float hum = dht.readHumidity();

  // Generowanie prostego interfejsu w HTML
  String html = "<html><body style='font-family:Arial; text-align:center;'>";
  html += "<h1>ESP32 IoT System - Zaliczenie</h1>";
  html += "<p>Temperatura: " + String(temp, 1) + " &deg;C</p>";
  html += "<p>Wilgotnosc: " + String(hum, 1) + " %</p>";
  html += "<p>Stan LED: " + String(ledState ? "Wlaczona" : "Wylaczona") + "</p>";
  html += "<a href='/api/led/on'><button style='padding:10px; background:green; color:white;'>Wlacz LED</button></a> ";
  html += "<a href='/api/led/off'><button style='padding:10px; background:red; color:white;'>Wylacz LED</button></a>";
  html += "</body></html>";
  server.send(200, "text/html", html);
}

//Pełny status JSON z temp, hum i led
void handleApiStatus() {
  float temp = dht.readTemperature();
  float hum = dht.readHumidity();
  String ledStr = ledState ? "\"ON\"" : "\"OFF\"";
  
  String json = "{\"temperature\": " + String(temp, 1) + ", \"humidity\": " + String(hum, 1) + ", \"led\": " + ledStr + "}";
  server.send(200, "application/json", json);
}

//Odczyt samego czujnika
void handleApiSensor() {
  float temp = dht.readTemperature();
  float hum = dht.readHumidity();
  String json = "{\"temperature\": " + String(temp, 1) + ", \"humidity\": " + String(hum, 1) + "}";
  server.send(200, "application/json", json);
}

// Endpoint GET: Włącza diodę LED
void handleApiLedOn() {
  ledState = 1;
  digitalWrite(LED_PIN, HIGH);
  server.send(200, "application/json", "{\"status\":\"ON\"}");
}

// Endpoint GET: Wyłącza diodę LED
void handleApiLedOff() {
  ledState = 0;
  digitalWrite(LED_PIN, LOW);
  server.send(200, "application/json", "{\"status\":\"OFF\"}");
}

// Endpoint POST: Zmienia stan diody LED na podstawie przesłanego parametru state
void handleApiLedPost() {
  if (server.hasArg("state")) {
    String state = server.arg("state");
    if (state == "on") {
      ledState = 1; digitalWrite(LED_PIN, HIGH);
    } else {
      ledState = 0; digitalWrite(LED_PIN, LOW);
    }
    server.send(200, "application/json", "{\"zmieniono_na\":\"" + state + "\"}");
  } else {
    // Zwrócenie błędu HTTP 400 (Bad Request) w przypadku braku parametru
    server.send(400, "application/json", "{\"blad\":\"brak parametru state\"}");
  }
}

// SETUP & LOOP
void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  dht.begin();

  // Czyszczenie pamięci Wi-Fi przed nawiązaniem nowego połączenia (rozwiązuje problemy z łącznością, które u mnie wystąpiły)
  WiFi.disconnect(true);
  delay(1000);
  WiFi.mode(WIFI_STA); // Ustawienie trybu stacji (klienta sieci)
  delay(1000);

  Serial.print("Laczenie z telefonem");
  WiFi.begin(ssid, password);
  
  // Oczekiwanie na przydzielenie adresu IP przez DHCP telefonu
  while (WiFi.status() != WL_CONNECTED) {
    delay(500); 
    Serial.print(".");
  }
  
  Serial.println("\nPolaczono z WiFi!");
  Serial.print("ADRES IP ESP32 TO: ");
  Serial.println(WiFi.localIP());

  // Rejestracja endpointów
  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/status", HTTP_GET, handleApiStatus);
  server.on("/api/sensor", HTTP_GET, handleApiSensor);
  server.on("/api/led/on", HTTP_GET, handleApiLedOn);
  server.on("/api/led/off", HTTP_GET, handleApiLedOff);
  server.on("/api/led", HTTP_POST, handleApiLedPost);
  server.begin();

  client.setServer(mqtt_server, 1883);
  client.setCallback(callback);
}

// Funkcja odpowiedzialna za nawiązywanie i wznawianie połączenia z MQTT
void reconnect() {
  while (!client.connected()) {
    Serial.print("Laczenie z MQTT...");
    if (client.connect(client_id)) {
      Serial.println(" OK!");
      client.subscribe(topic_led_set); // Nasłuchujemy komend ON/OFF
    } else {
      delay(2000);
    }
  }
}

void loop() {
  server.handleClient(); 

  if (!client.connected()) {
    reconnect();
  }
  client.loop();

  unsigned long teraz = millis();
  if (teraz - ostatniWysyl > 5000) {
    ostatniWysyl = teraz;
    float temp = dht.readTemperature();
    float hum = dht.readHumidity();
    
    //Publikacja na osobne tematy
    client.publish(topic_temp, String(temp, 1).c_str());
    client.publish(topic_hum, String(hum, 1).c_str());
    client.publish(topic_led_status, ledState ? "ON" : "OFF");
  }
}