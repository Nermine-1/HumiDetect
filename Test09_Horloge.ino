// =====================================================
// TEST 9 : HORLOGE GROVE HIGH PRECISION RTC (puce PCF85063TP, adresse 0x51)
// Branchement (Grove) : SDA -> A4, SCL -> A5, VCC -> 5V, GND -> GND
// Mettre la pile bouton CR1225 pour qu'elle garde l'heure.
// Pas besoin de bibliothèque : on parle à la puce directement (Wire).
//
// METTRE A L'HEURE : dans le moniteur série (9600 bauds, "Nouvelle ligne"),
// taper par exemple :  H2026-11-13 15:30:00   puis Entrée.
// Résultat attendu : la date et l'heure s'affichent chaque seconde.
// Débrancher puis rebrancher l'Arduino : l'heure doit continuer (grâce à la pile).
// =====================================================
#include <Wire.h>

const byte RTC_ADR = 0x51;

byte bcdVersNb(byte v) { return (v >> 4) * 10 + (v & 0x0F); }
byte nbVersBcd(byte v) { return ((v / 10) << 4) | (v % 10); }

void rtcDemarrer() {   // s'assure que l'horloge tourne en mode 24 h
  Wire.beginTransmission(RTC_ADR); Wire.write(0x00);
  if (Wire.endTransmission() != 0) return;
  Wire.requestFrom(RTC_ADR, (byte)1);
  byte c = Wire.read();
  c &= ~0x20;   // bit STOP = 0 : l'horloge tourne
  c &= ~0x02;   // mode 24 h
  Wire.beginTransmission(RTC_ADR); Wire.write(0x00); Wire.write(c); Wire.endTransmission();
}

bool rtcLire(int &an, byte &mois, byte &jour, byte &h, byte &m, byte &s, bool &heureFiable) {
  Wire.beginTransmission(RTC_ADR); Wire.write(0x04);
  if (Wire.endTransmission() != 0) return false;
  if (Wire.requestFrom(RTC_ADR, (byte)7) != 7) return false;
  byte sec = Wire.read();
  s = bcdVersNb(sec & 0x7F);
  m = bcdVersNb(Wire.read() & 0x7F);
  h = bcdVersNb(Wire.read() & 0x3F);
  jour = bcdVersNb(Wire.read() & 0x3F);
  Wire.read();                                  // jour de la semaine (non utilisé)
  mois = bcdVersNb(Wire.read() & 0x1F);
  an = 2000 + bcdVersNb(Wire.read());
  heureFiable = !(sec & 0x80);                  // bit OS = 1 : l'heure a été perdue
  return true;
}

void rtcRegler(int an, byte mois, byte jour, byte h, byte m, byte s) {
  Wire.beginTransmission(RTC_ADR);
  Wire.write(0x04);
  Wire.write(nbVersBcd(s));          // écrire les secondes efface le bit OS
  Wire.write(nbVersBcd(m));
  Wire.write(nbVersBcd(h));
  Wire.write(nbVersBcd(jour));
  Wire.write(0);
  Wire.write(nbVersBcd(mois));
  Wire.write(nbVersBcd(an - 2000));
  Wire.endTransmission();
}

void lireCommande() {
  if (!Serial.available()) return;
  String l = Serial.readStringUntil('\n');
  l.trim();
  if (l.length() >= 20 && (l[0] == 'H' || l[0] == 'h')) {
    int an = l.substring(1, 5).toInt();
    byte mo = l.substring(6, 8).toInt(), j = l.substring(9, 11).toInt();
    byte h = l.substring(12, 14).toInt(), mi = l.substring(15, 17).toInt(), s = l.substring(18, 20).toInt();
    rtcRegler(an, mo, j, h, mi, s);
    Serial.println(F("Heure reglee."));
  }
}

void deuxChiffres(byte v) { if (v < 10) Serial.print('0'); Serial.print(v); }

void setup() {
  Serial.begin(9600);
  Wire.begin();
  rtcDemarrer();
  Serial.println(F("Test horloge. Pour regler : H2026-11-13 15:30:00"));
}

void loop() {
  lireCommande();
  int an; byte mo, j, h, mi, s; bool fiable;
  if (rtcLire(an, mo, j, h, mi, s, fiable)) {
    deuxChiffres(j); Serial.print('/'); deuxChiffres(mo); Serial.print('/'); Serial.print(an);
    Serial.print(' '); deuxChiffres(h); Serial.print(':'); deuxChiffres(mi); Serial.print(':'); deuxChiffres(s);
    if (!fiable) Serial.print(F("  (heure perdue : a regler)"));
    Serial.println();
  } else {
    Serial.println(F("Horloge introuvable : verifier les fils (Test 4)."));
  }
  delay(1000);
}
