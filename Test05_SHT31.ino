// =====================================================
// TEST 5 : CAPTEUR D'AIR GROVE SHT31 (température + humidité)
// Branchement (Grove) : SDA -> A4, SCL -> A5, VCC -> 5V, GND -> GND
// Bibliothèque : "Adafruit SHT31 Library" (installe aussi Adafruit BusIO)
// Résultat attendu : la température de la pièce (environ 18-24 °C)
// et l'humidité (environ 40-70 %). Souffler dessus : l'humidité monte.
// =====================================================
#include <Wire.h>
#include <Adafruit_SHT31.h>

Adafruit_SHT31 sht;

void setup() {
  Serial.begin(9600);
  if (!sht.begin(0x44)) {
    Serial.println(F("SHT31 introuvable : verifier les fils (Test 4)."));
    while (true) {}
  }
  Serial.println(F("SHT31 OK"));
}

void loop() {
  float t = sht.readTemperature();
  float h = sht.readHumidity();
  if (isnan(t) || isnan(h)) {
    Serial.println(F("Erreur de lecture"));
  } else {
    Serial.print(F("Air : ")); Serial.print(t, 1);
    Serial.print(F(" C   Humidite : ")); Serial.print(h, 1); Serial.println(F(" %"));
  }
  delay(1000);
}
