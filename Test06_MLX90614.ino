// =====================================================
// TEST 6 : CAPTEUR INFRAROUGE MLX90614 (température du mur sans contact)
// Branchement : SDA -> A4, SCL -> A5, VCC -> 5V, GND -> GND
// Bibliothèque : "Adafruit MLX90614 Library"
// Résultat attendu :
//  - "Objet" = température de ce que le capteur vise (le mur)
//  - "Capteur" = température du capteur lui-même (≈ la pièce)
// Viser un mur près d'une fenêtre : il doit être plus froid que l'air.
// Viser sa main : environ 30-34 °C.
// =====================================================
#include <Wire.h>
#include <Adafruit_MLX90614.h>

Adafruit_MLX90614 mlx;

void setup() {
  Serial.begin(9600);
  if (!mlx.begin()) {
    Serial.println(F("MLX90614 introuvable : verifier les fils (Test 4)."));
    while (true) {}
  }
  Serial.println(F("MLX90614 OK"));
}

void loop() {
  Serial.print(F("Objet (mur) : ")); Serial.print(mlx.readObjectTempC(), 1);
  Serial.print(F(" C   Capteur : ")); Serial.print(mlx.readAmbientTempC(), 1);
  Serial.println(F(" C"));
  delay(1000);
}
