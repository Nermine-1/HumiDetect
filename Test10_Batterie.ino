// =====================================================
// TEST 10 : LA BATTERIE EXTERNE VARTA TIENT-ELLE L'ARDUINO ALLUME ?
// Certaines batteries externes se coupent toutes seules quand l'appareil
// consomme peu. Ce test le vérifie.
// Branchement : la LED du Test 1 (D6) + l'Arduino branché sur la batterie
// (câble USB, PAS sur l'ordinateur).
// Résultat attendu : la LED clignote 1 fois par seconde.
// Au bout de 5 minutes, elle clignote 3 fois vite puis continue :
// si elle clignote encore après 10 minutes, la batterie convient.
// Si elle s'arrête : la batterie s'est coupée (noter au bout de combien de temps).
// =====================================================
const byte PIN_LED = 6;

void setup() {
  pinMode(PIN_LED, OUTPUT);
}

void loop() {
  static unsigned long dernierSignal = 0;
  if (millis() - dernierSignal >= 300000UL) {     // toutes les 5 minutes
    dernierSignal = millis();
    for (byte i = 0; i < 3; i++) {
      digitalWrite(PIN_LED, HIGH); delay(100);
      digitalWrite(PIN_LED, LOW);  delay(100);
    }
  }
  digitalWrite(PIN_LED, HIGH); delay(150);
  digitalWrite(PIN_LED, LOW);  delay(850);
}
