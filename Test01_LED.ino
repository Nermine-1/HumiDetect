// =====================================================
// TEST 1 : LA LED
// Branchement : D6 -> résistance 220 ohms -> patte longue (+) de la LED
//               patte courte (-) de la LED -> GND
// Résultat attendu : la LED clignote toutes les demi-secondes.
// =====================================================
const byte PIN_LED = 6;

void setup() {
  pinMode(PIN_LED, OUTPUT);
  Serial.begin(9600);
  Serial.println(F("Test LED : la LED doit clignoter."));
}

void loop() {
  digitalWrite(PIN_LED, HIGH);   // allume
  delay(500);
  digitalWrite(PIN_LED, LOW);    // éteint
  delay(500);
}
