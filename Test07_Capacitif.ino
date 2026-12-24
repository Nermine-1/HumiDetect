// =====================================================
// TEST 7 : CAPTEUR CAPACITIF GROVE (mur déjà humide) + ETALONNAGE
// Branchement (Grove) : signal (fil jaune) -> A2, VCC -> 5V, GND -> GND
// Pas de bibliothèque.
//
// ETALONNAGE (à faire une fois, noter les valeurs) :
//   1. Capteur posé à plat sur un MUR SEC          -> noter la valeur = CAP_SEC
//   2. Capteur posé à plat sur une EPONGE HUMIDE   -> noter la valeur = CAP_HUMIDE
//   (toujours appuyer de la même façon, à plat)
// Puis recopier ces deux nombres dans le programme final HumiDetect.
// Souvent : la valeur BAISSE quand c'est humide. Le programme gère les deux sens.
// =====================================================
const byte PIN_CAP = A2;

void setup() {
  Serial.begin(9600);
  Serial.println(F("Test capacitif : poser le capteur a plat (mur sec, puis eponge humide)."));
}

void loop() {
  long somme = 0;
  for (byte i = 0; i < 20; i++) {   // moyenne de 20 lectures
    somme += analogRead(PIN_CAP);
    delay(10);
  }
  Serial.print(F("Valeur brute (0-1023) : "));
  Serial.println(somme / 20);
  delay(500);
}
