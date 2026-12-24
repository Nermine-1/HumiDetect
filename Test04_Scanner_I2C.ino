// =====================================================
// TEST 4 : QUI EST BRANCHE SUR LE BUS I2C ?
// Tous les modules I2C sont branchés sur les mêmes fils :
//   SDA -> A4, SCL -> A5, VCC -> 5V, GND -> GND
// Adresses attendues :
//   0x44 = SHT31 (air)      0x5A = MLX90614 (infrarouge)
//   0x51 = horloge RTC      0x27 ou 0x3F = écran LCD I2C (si écran 4 fils)
// Ouvrir le moniteur série (9600 bauds).
// =====================================================
#include <Wire.h>

const __FlashStringHelper* nom(byte a) {
  switch (a) {
    case 0x44: case 0x45: return F("SHT31 (air)");
    case 0x5A: return F("MLX90614 (infrarouge)");
    case 0x51: return F("Horloge RTC");
    case 0x27: case 0x3F: return F("Ecran LCD I2C");
    default: return F("module inconnu");
  }
}

void setup() {
  Serial.begin(9600);
  Wire.begin();
}

void loop() {
  Serial.println(F("--- Recherche des modules I2C ---"));
  byte n = 0;
  for (byte a = 1; a < 127; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      Serial.print(F("Trouve 0x")); if (a < 16) Serial.print('0');
      Serial.print(a, HEX); Serial.print(F(" : ")); Serial.println(nom(a));
      n++;
    }
  }
  if (n == 0) Serial.println(F("Aucun module : verifier SDA (A4), SCL (A5), 5V, GND."));
  delay(5000);
}
