
#include <Arduino.h>
#include <WiFi.h>
#include <Wire.h>
#include <ArduinoMqttClient.h>
#include <ESP32Servo.h>
#include <LiquidCrystal_I2C.h>

// ======================================
// 1. CONFIGURATION WIFI
// ======================================

const char* WIFI_SSID = "Wokwi-GUEST";
const char* WIFI_PASSWORD = "";

// ======================================
// 2. CONFIGURATION MQTT
// ======================================

// Utiliser le même broker que PC1
const char* MQTT_BROKER = "10.90.123.200";
const int MQTT_PORT = 1883;

// Identifiant unique de PC2
const char* MQTT_CLIENT_ID = "SmartParking_P07_Acces";

// Topics des deux places (PC1)
const char* TOPIC_PLACE1 = "smartparking/P06/place1/etat";
const char* TOPIC_PLACE2 = "smartparking/P06/place2/etat";

// Topics de la barrière
const char* TOPIC_BARRIERE_CMD = "smartparking/barriere/commande";
const char* TOPIC_BARRIERE_ETAT = "smartparking/barriere/etat";

// ======================================
// 3. BROCHES ESP32
// ======================================

#define SERVO_PIN 18
#define LED_GREEN 26
#define LED_RED 27

#define LCD_SDA 21
#define LCD_SCL 22

// ======================================
// 4. OBJETS
// ======================================

WiFiClient wifiClient;
MqttClient mqttClient(wifiClient);

Servo barriere;

LiquidCrystal_I2C lcd(0x27, 16, 2);

// ======================================
// 5. VARIABLES
// ======================================

// États reçus depuis PC1
bool place1Occupee = false;
bool place2Occupee = false;

bool place1Recue = false;
bool place2Recue = false;

// État de la barrière
bool barriereOuverte = false;

// Nombre de places libres
int placesLibres = 0;

// Gestion des reconnexions
unsigned long derniereTentativeMQTT = 0;
const unsigned long INTERVALLE_MQTT = 5000;

// ======================================
// 6. FONCTIONS WIFI
// ======================================

void connecterWiFi() {

    Serial.print("Connexion WiFi");

    WiFi.begin(WIFI_SSID, WIFI_PASSWORD, 6);

    while (WiFi.status() != WL_CONNECTED) {
        delay(300);
        Serial.print(".");
    }

    Serial.println();
    Serial.println("WiFi connecte !");

    Serial.print("Adresse IP : ");
    Serial.println(WiFi.localIP());
}

// ======================================
// 7. AFFICHAGE LCD
// ======================================

void afficherLCD() {

    lcd.clear();

    if (!place1Recue || !place2Recue) {
        lcd.setCursor(0, 0);
        lcd.print("Attente PC1...");
        lcd.setCursor(0, 1);
        lcd.print("MQTT en cours");
        return;
    }

    lcd.setCursor(0, 0);
    lcd.print("Places libres:");

    lcd.setCursor(0, 1);
    lcd.print(placesLibres);
    lcd.print(" / 2 ");

    if (placesLibres == 0) {
        lcd.print("COMPLET");
    } else {
        lcd.print("DISPO");
    }
}

// ======================================
// 8. CALCUL ET SIGNALISATION GLOBALE
// ======================================

void actualiserParking() {

    // Attendre la réception des deux états
    if (!place1Recue || !place2Recue) {
        digitalWrite(LED_GREEN, LOW);
        digitalWrite(LED_RED, LOW);
        afficherLCD();
        return;
    }

    placesLibres = 0;

    if (!place1Occupee) {
        placesLibres++;
    }

    if (!place2Occupee) {
        placesLibres++;
    }

    // Parking complet : LED rouge
    // Parking non complet : LED verte

    if (placesLibres == 0) {
        digitalWrite(LED_RED, HIGH);
        digitalWrite(LED_GREEN, LOW);
    } else {
        digitalWrite(LED_RED, LOW);
        digitalWrite(LED_GREEN, HIGH);
    }

    afficherLCD();

    Serial.println("----------------------");
    Serial.print("Place 1 : ");
    Serial.println(place1Occupee ? "OCCUPEE" : "LIBRE");

    Serial.print("Place 2 : ");
    Serial.println(place2Occupee ? "OCCUPEE" : "LIBRE");

    Serial.print("Places libres : ");
    Serial.println(placesLibres);

    Serial.println("----------------------");
}

// ======================================
// 9. COMMANDER LA BARRIERE
// ======================================

void commanderBarriere(bool ouvrir) {

    barriereOuverte = ouvrir;

    if (barriereOuverte) {

        barriere.write(90);

        Serial.println("Barriere OUVERTE");

    } else {

        barriere.write(0);

        Serial.println("Barriere FERMEE");
    }

    // Publier l'état de la barrière
    String etat = barriereOuverte ? "OUVERT" : "FERME";

    mqttClient.beginMessage(
    
        TOPIC_BARRIERE_ETAT,
        etat.length(),
        true,
        1
    );

    mqttClient.print(etat);
    mqttClient.endMessage();

    Serial.print("Etat publie : ");
    Serial.println(etat);
}

// ======================================
// 10. RECEPTION DES MESSAGES MQTT
// ======================================

void recevoirMessageMQTT(int taille) {

    String topic = mqttClient.messageTopic();
    String message = "";

    while (mqttClient.available()) {
        message += (char)mqttClient.read();
    }

    message.trim();
    message.toUpperCase();

    Serial.println();
    Serial.println("Message MQTT recu");

    Serial.print("Topic : ");
    Serial.println(topic);

    Serial.print("Message : ");
    Serial.println(message);

    // Reception de la place 1
    if (topic == TOPIC_PLACE1) {

        if (message == "LIBRE") {
            place1Occupee = false;
            place1Recue = true;
        }
        else if (message == "OCCUPEE") {
            place1Occupee = true;
            place1Recue = true;
        }

        actualiserParking();
    }

    // Reception de la place 2
    else if (topic == TOPIC_PLACE2) {

        if (message == "LIBRE") {
            place2Occupee = false;
            place2Recue = true;
        }
        else if (message == "OCCUPEE") {
            place2Occupee = true;
            place2Recue = true;
        }

        actualiserParking();
    }

    // Reception des commandes de la barriere
    else if (topic == TOPIC_BARRIERE_CMD) {

        if (message == "OUVRIR") {
            commanderBarriere(true);
        }

        else if (message == "FERMER") {
            commanderBarriere(false);
        }
    }
}

// ======================================
// 11. CONNEXION MQTT
// ======================================

void connecterMQTT() {

    if (WiFi.status() != WL_CONNECTED) {
        return;
    }

    Serial.print("Connexion MQTT... ");

    if (!mqttClient.connect(MQTT_BROKER, MQTT_PORT)) {

        Serial.print("Echec MQTT : ");
        Serial.println(mqttClient.connectError());

        return;
    }

    Serial.println("Connecte au broker !");

    // S'abonner aux deux places
    mqttClient.subscribe(TOPIC_PLACE1, 1);
    mqttClient.subscribe(TOPIC_PLACE2, 1);

    // S'abonner aux commandes de la barriere
    mqttClient.subscribe(TOPIC_BARRIERE_CMD, 1);

    Serial.println("Abonnement MQTT effectue");

    // Publier l'état initial de la barrière
    String etat = barriereOuverte ? "OUVERT" : "FERME";

    mqttClient.beginMessage(
        TOPIC_BARRIERE_ETAT,
        etat.length(),
        true,
        1
    );

    mqttClient.print(etat);
    mqttClient.endMessage();
}

// ======================================
// 12. INITIALISATION
// ======================================

void setup() {

    Serial.begin(115200);

    // Configuration LEDs
    pinMode(LED_GREEN, OUTPUT);
    pinMode(LED_RED, OUTPUT);

    digitalWrite(LED_GREEN, LOW);
    digitalWrite(LED_RED, LOW);

    // Initialisation LCD
    Wire.begin(LCD_SDA, LCD_SCL);

    lcd.init();
    lcd.backlight();

    lcd.setCursor(0, 0);
    lcd.print("SMART PARKING");

    lcd.setCursor(0, 1);
    lcd.print("Demarrage...");

    // Initialisation du servo
    barriere.setPeriodHertz(50);
    barriere.attach(SERVO_PIN, 500, 2400);

    // Barrière initialement fermée
    barriere.write(0);
    barriereOuverte = false;

    delay(1000);

    // Connexion WiFi
    connecterWiFi();

    // Configuration MQTT
    mqttClient.setId(MQTT_CLIENT_ID);
    mqttClient.onMessage(recevoirMessageMQTT);

    // Connexion au broker
    connecterMQTT();

    afficherLCD();
}

// ======================================
// 13. BOUCLE PRINCIPALE
// ======================================

void loop() {

    // Maintenir la connexion MQTT
    if (!mqttClient.connected()) {

        if (millis() - derniereTentativeMQTT >= INTERVALLE_MQTT) {

            derniereTentativeMQTT = millis();

            connecterMQTT();
        }
    }
    else {

        // Traiter les messages entrants
        mqttClient.poll();
    }

    delay(5);
}
