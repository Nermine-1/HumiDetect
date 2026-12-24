// =====================================================
// TEST 8 : SONDE EXTERIEURE DS18B20 (One Wire, câble 2 m)
// Branchement (Grove) : signal (fil jaune) -> D7, VCC -> 5V, GND -> GND
// (la version Grove a déjà sa résistance)
// Bibliothèques : "OneWire" et "DallasTemperature"
// Résultat attendu : la température autour de la sonde.
// Serrer la sonde dans la main : la température monte.
// =====================================================
#include <OneWire.h>
#include <DallasTemperature.h>

const byte PIN_SONDE = 7;
OneWire unFil(PIN_SONDE);
DallasTemperature sonde(&unFil);

void setup() {
  Serial.begin(9600);
  sonde.begin();
  Serial.print(F("Sondes trouvees : "));
  Serial.println(sonde.getDeviceCount());
}

void loop() {
  sonde.requestTemperatures();          // lance la mesure (environ 0,75 s)
  float t = sonde.getTempCByIndex(0);
  if (t == DEVICE_DISCONNECTED_C) {
    Serial.println(F("Sonde absente : verifier le fil jaune sur D7."));
  } else {
    Serial.print(F("Exterieur : ")); Serial.print(t, 1); Serial.println(F(" C"));
  }
  delay(1000);
}
