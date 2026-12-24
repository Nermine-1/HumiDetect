// =====================================================
// TEST 3 : L'ECRAN LCD 16x2 (+ potentiomètre)
// Choisir le type d'écran juste en dessous :
//   0 = écran avec une rangée de 16 broches (le plus probable)
//   1 = écran avec un petit connecteur 4 fils (I2C : GND, VCC, SDA, SCL)
#define ECRAN_I2C 0
//
// Branchement écran 16 broches (broche écran -> Arduino) :
//   1 VSS -> GND        2 VDD -> 5V        3 V0 -> patte du MILIEU du potentiomètre
//   4 RS  -> D12        5 RW  -> GND       6 E  -> D11
//   11 D4 -> D5        12 D5 -> D4        13 D6 -> D3        14 D7 -> A1
//   15 A (rétroéclairage +) -> 5V (via 220 ohms si pas de résistance sur l'écran)
//   16 K (rétroéclairage -) -> GND
//   Potentiomètre : une patte du bout -> 5V, l'autre patte du bout -> GND
// Branchement écran I2C : GND, VCC -> 5V, SDA -> A4, SCL -> A5
//
// Résultat attendu : "HumiDetect" et un compteur de secondes.
// Si l'écran est allumé mais vide (ou plein de carrés) : TOURNER LE POTENTIOMETRE.
// =====================================================
#if ECRAN_I2C
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
LiquidCrystal_I2C lcd(0x27, 16, 2);   // si rien ne s'affiche, essayer 0x3F (voir Test 4)
#else
#include <LiquidCrystal.h>
LiquidCrystal lcd(12, 11, 5, 4, 3, A1); // RS, E, D4, D5, D6, D7
#endif

void setup() {
#if ECRAN_I2C
  lcd.init();
  lcd.backlight();
#else
  lcd.begin(16, 2);
#endif
  lcd.print(F("HumiDetect"));
  lcd.setCursor(0, 1);
  lcd.print(F("Groupe 2"));
  delay(2000);
}

void loop() {
  lcd.setCursor(0, 1);
  lcd.print(F("Temps : "));
  lcd.print(millis() / 1000);
  lcd.print(F(" s   "));
  delay(500);
}
