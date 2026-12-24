// =====================================================================
//  HUMIDETECT - Détecteur santé du logement (Groupe 2)
//  Arduino Uno R3
//  Mode VISITE (avant de signer le bail) + mode CONTINU (au mur)
//
//  Matériel :
//   - MLX90614 (infrarouge)        : température du MUR, sans contact  (I2C 0x5A)
//   - Grove SHT31                  : température + humidité de l'AIR    (I2C 0x44)
//   - Grove capacitif (anti-corr.) : mur déjà humide en surface         (A2)
//   - DS18B20 One Wire             : sonde EXTERIEURE (température)     (D7)
//   - Grove High Precision RTC     : date et heure (PCF85063TP)         (I2C 0x51)
//   - Ecran LCD 16x2 (contraste : V0 relié au GND, plus de potentiomètre)
//   - Bouton bleu Gravity DFR0029-B (D2) : mesurer / bilan / "je respire mal"
//   - Bouton 6 pattes à accrochage (D8) : mode visite ou continu
//   - Bouton 4 pattes (A0) : appui court = page suivante, appui long = profil sensible
//   - 3 LED : verte (D13), jaune (D10), rouge (D6)
//   - Alimentation : USB (batterie externe VARTA en visite, chargeur en continu)
//
//  Câblage avec le GROVE BASE SHIELD (interrupteur sur 5V) :
//   - SHT31 et horloge RTC -> ports I2C du shield
//   - capteur capacitif     -> port A2      sonde extérieure -> port D7
//   - infrarouge (Gravity), écran, LED et boutons -> breadboard + broches bleues du shield
//   - ports à laisser VIDES : A0, A1, A3, D2, D3, D4, D5, D6, D8, UART
//  Les broches utilisées n'ont pas changé : le code est le même qu'avant le shield.
//
//  Journal : mémoire EEPROM de l'Arduino (pas de carte SD).
//  Commandes dans le moniteur série (9600 bauds, "Nouvelle ligne") :
//    H2026-11-13 15:30:00  -> régler l'horloge
//    J                     -> afficher le journal
//    E                     -> effacer le journal
// =====================================================================
#include <Wire.h>
#include <EEPROM.h>
#include <Adafruit_MLX90614.h>
#include <Adafruit_SHT31.h>
#include <OneWire.h>
#include <DallasTemperature.h>

// ---------------------------------------------------------------------
//  REGLAGES A ADAPTER APRES LES TESTS
// ---------------------------------------------------------------------
#define ECRAN_I2C 0              // 0 = écran 16 broches, 1 = écran 4 fils I2C (Test 3)
const byte NB_LED = 3;           // 3 LED : verte, jaune (= attention), rouge. Mettre 1 si une seule LED
const bool BOUTONS_6P_ACCROCHAGE = true;  // true si le bouton 6 pattes reste enfoncé (Test 2)
const int CAP_SEC = 724;         // valeur du capacitif sur un mur SEC      (Test 7)
const int CAP_HUMIDE = 615;      // valeur du capacitif sur une éponge humide (Test 7)
const byte SEUIL_CAP = 40;       // au-dessus de 40 % : mur humide -> verdict + 1 cran
const bool DEMO = false;         // true = temps accélérés pour la démonstration

// ---------------------------------------------------------------------
//  BROCHES
// ---------------------------------------------------------------------
const byte PIN_BLEU = 2;         // bouton principal (HIGH quand appuyé)
const byte PIN_LED_R = 6;        // LED unique, ou LED rouge
const byte PIN_LED_O = 10;       // LED jaune = attention (si 3 LED)
const byte PIN_LED_V = 13;       // LED verte  (si 3 LED)
const byte PIN_SONDE = 7;        // DS18B20 extérieur
const byte PIN_MODE = 8;         // bouton 6 pattes : enfoncé = VISITE
const byte PIN_BOUTON4 = A0;     // bouton 4 pattes : court = page suivante, long = profil sensible
const byte PIN_CAP = A2;         // capteur capacitif

#if ECRAN_I2C
#include <LiquidCrystal_I2C.h>
LiquidCrystal_I2C lcd(0x27, 16, 2);
#else
#include <LiquidCrystal.h>
LiquidCrystal lcd(12, 11, 5, 4, 3, A1);   // RS, E, D4, D5, D6, D7
#endif

// ---------------------------------------------------------------------
//  TEMPS
// ---------------------------------------------------------------------
const unsigned long STAB_MS      = DEMO ? 5000UL  : 60000UL;   // stabilisation en visite
const unsigned long INTERVALLE_MS = DEMO ? 5000UL : 600000UL;  // mesure continue (10 min)
const int ECHELLE                = DEMO ? 60 : 1;              // accélère le risque cumulé
const unsigned long VEILLE_MS    = 60000UL;                    // écran éteint après 1 min

// ---------------------------------------------------------------------
//  OBJETS
// ---------------------------------------------------------------------
Adafruit_MLX90614 mlx;
Adafruit_SHT31 sht;
OneWire unFil(PIN_SONDE);
DallasTemperature sonde(&unFil);

// ---------------------------------------------------------------------
//  ETATS
// ---------------------------------------------------------------------
enum Etat : byte { E_STAB, E_PRET, E_MESURE, E_RESULTAT, E_BILAN, E_ATTENTE };
Etat etat = E_STAB;
unsigned long tEtat = 0;

// Données de la dernière mesure
float tMur, tAir, hrAir, hrSurf, capPct, tExt;
bool airOk = false, murOk = false, sondeOk = false, dejaMesure = false;
byte niveau = 0;                 // 0 SAIN, 1 A SURVEILLER, 2 RISQUE
byte conseil = 0;                // 0 AERER, 1 CHAUFFER, 2 AERER PEU UTILE

// Visite
byte zone = 1, zoneRes = 0, nOK = 0, nAtt = 0, nRis = 0;
// Continu
int risque = 0, acariens = 0;
byte niveauPrec = 0;
bool premiere = true;
unsigned long derniereMesure = 0;
// Ecran
byte page = 0;
bool ecranAllume = true;
unsigned long tVeille = 0, finMessage = 0;
// LED : 0 sain, 1 attention, 2 risque, 3 mesure en cours, 4 éteinte
byte ledEtat = 4;
// Mode
bool visite = true, visitePrec = true, sensible = false;
bool mlxOk = false, shtOk = false;

// =====================================================================
//  CALCULS (formules du projet)
// =====================================================================
float es(float t) {                       // pression de vapeur saturante (hPa)
  return 6.112 * exp(17.62 * t / (243.12 + t));
}
float hrSurface(float tA, float hrA, float tM) {   // humidité à la surface du mur
  float h = hrA * es(tA) / es(tM);
  return constrain(h, 0, 100);
}
float absHum(float hr, float t) {         // humidité absolue (g/m3)
  return 216.7 * (hr / 100.0) * es(t) / (273.15 + t);
}
byte niveauDe(float h) {
  float so = sensible ? 65 : 70;
  float sr = sensible ? 75 : 80;
  if (h >= sr) return 2;
  if (h >= so) return 1;
  return 0;
}
byte niveauRisque() {                     // risque cumulé (en minutes) -> niveau
  int seuilO = sensible ? 180 : 360;      // 3 h ou 6 h
  if (risque >= 1440) return 2;           // 24 h
  if (risque >= seuilO) return 1;
  return 0;
}
void calculerConseil() {
  if (sondeOk) {
    // L'air du dehors contient AU MAXIMUM absHum(100 %, tExt).
    // Si la pièce contient nettement plus d'eau, aérer assèche forcément.
    if (absHum(hrAir, tAir) >= absHum(100, tExt) + 1.0) conseil = 0;   // AERER
    else if (tAir < 18) conseil = 1;                                    // CHAUFFER
    else conseil = 2;                                                   // AERER PEU UTILE
  } else {
    conseil = (tAir < 18) ? 1 : 0;        // sans sonde : règle simple
  }
}

// =====================================================================
//  TEXTES (16 caractères maximum par ligne)
// =====================================================================
const __FlashStringHelper* nomNiveau(byte n) {
  if (n == 0) return F("SAIN");
  if (n == 1) return F("A SURVEILLER");
  return F("RISQUE");
}
const __FlashStringHelper* nomConseil() {
  if (conseil == 0) return F("AERER");
  if (conseil == 1) return F("CHAUFFER");
  return F("AERER PEU UTILE");
}

// =====================================================================
//  HORLOGE PCF85063TP (adresse 0x51), sans bibliothèque
// =====================================================================
const byte RTC_ADR = 0x51;
bool rtcOk = false;
struct Date { byte an, mois, jour, h, m, s; };

byte bcdVersNb(byte v) { return (v >> 4) * 10 + (v & 0x0F); }
byte nbVersBcd(byte v) { return ((v / 10) << 4) | (v % 10); }

bool rtcDemarrer() {
  Wire.beginTransmission(RTC_ADR); Wire.write(0x00);
  if (Wire.endTransmission() != 0) return false;
  Wire.requestFrom(RTC_ADR, (byte)1);
  byte c = Wire.read();
  c &= ~0x22;                             // horloge en marche + mode 24 h
  Wire.beginTransmission(RTC_ADR); Wire.write(0x00); Wire.write(c); Wire.endTransmission();
  return true;
}
bool rtcLire(Date &d) {
  if (!rtcOk) return false;
  Wire.beginTransmission(RTC_ADR); Wire.write(0x04);
  if (Wire.endTransmission() != 0) return false;
  if (Wire.requestFrom(RTC_ADR, (byte)7) != 7) return false;
  d.s = bcdVersNb(Wire.read() & 0x7F);
  d.m = bcdVersNb(Wire.read() & 0x7F);
  d.h = bcdVersNb(Wire.read() & 0x3F);
  d.jour = bcdVersNb(Wire.read() & 0x3F);
  Wire.read();
  d.mois = bcdVersNb(Wire.read() & 0x1F);
  d.an = bcdVersNb(Wire.read());
  return true;
}
void rtcRegler(byte an, byte mois, byte jour, byte h, byte m, byte s) {
  Wire.beginTransmission(RTC_ADR);
  Wire.write(0x04);
  Wire.write(nbVersBcd(s)); Wire.write(nbVersBcd(m)); Wire.write(nbVersBcd(h));
  Wire.write(nbVersBcd(jour)); Wire.write(0); Wire.write(nbVersBcd(mois)); Wire.write(nbVersBcd(an));
  Wire.endTransmission();
}
void p2(Print &p, byte v) { if (v < 10) p.print('0'); p.print(v); }

// =====================================================================
//  JOURNAL DANS L'EEPROM (127 événements, le plus ancien est remplacé)
//  Octets 0-1 : prochaine case ; octet 2 : nombre d'événements ; puis 8 octets / événement
// =====================================================================
const byte T_SYMPTOME = 1, T_ORANGE = 2, T_ROUGE = 3;
const int J_DEBUT = 4;
const byte J_MAX = 127;
struct Evt { byte an, mois, jour, h, m, type, hrSurf; int8_t tMur; };

void journalEffacer() {
  EEPROM.update(0, 0); EEPROM.update(1, 0); EEPROM.update(2, 0);
}
void journalAjouter(byte type) {
  word idx = EEPROM.read(0) | (EEPROM.read(1) << 8);
  byte nb = EEPROM.read(2);
  if (idx >= J_MAX || nb > J_MAX) { idx = 0; nb = 0; }   // EEPROM neuve
  Evt e;
  Date d;
  if (rtcLire(d)) { e.an = d.an; e.mois = d.mois; e.jour = d.jour; e.h = d.h; e.m = d.m; }
  else { e.an = 0; e.mois = 0; e.jour = 0; e.h = 0; e.m = 0; }
  e.type = type;
  e.hrSurf = (byte)constrain(hrSurf + 0.5, 0, 100);
  e.tMur = (int8_t)constrain(tMur, -40, 80);
  EEPROM.put(J_DEBUT + idx * sizeof(Evt), e);
  idx = (idx + 1) % J_MAX;
  if (nb < J_MAX) nb++;
  EEPROM.update(0, idx & 0xFF); EEPROM.update(1, idx >> 8); EEPROM.update(2, nb);
}
void journalAfficher() {
  word idx = EEPROM.read(0) | (EEPROM.read(1) << 8);
  byte nb = EEPROM.read(2);
  if (idx >= J_MAX || nb > J_MAX) nb = 0;
  Serial.println(F("date;evenement;HR surface (%);T mur (C)"));
  for (byte i = 0; i < nb; i++) {
    word k = (idx + J_MAX - nb + i) % J_MAX;
    Evt e;
    EEPROM.get(J_DEBUT + k * sizeof(Evt), e);
    Serial.print(F("20")); p2(Serial, e.an); Serial.print('-'); p2(Serial, e.mois); Serial.print('-');
    p2(Serial, e.jour); Serial.print(' '); p2(Serial, e.h); Serial.print(':'); p2(Serial, e.m); Serial.print(';');
    if (e.type == T_SYMPTOME) Serial.print(F("je respire mal"));
    else if (e.type == T_ORANGE) Serial.print(F("alerte orange"));
    else Serial.print(F("alerte rouge"));
    Serial.print(';'); Serial.print(e.hrSurf); Serial.print(';'); Serial.println(e.tMur);
  }
  Serial.print(nb); Serial.println(F(" evenement(s)"));
}

// =====================================================================
//  COMMANDES DU MONITEUR SERIE
// =====================================================================
void lireCommande() {
  if (!Serial.available()) return;
  String l = Serial.readStringUntil('\n');
  l.trim();
  if (l.length() == 0) return;
  char c = toupper(l[0]);
  if (c == 'H' && l.length() >= 20) {
    rtcRegler(l.substring(3, 5).toInt(), l.substring(6, 8).toInt(), l.substring(9, 11).toInt(),
              l.substring(12, 14).toInt(), l.substring(15, 17).toInt(), l.substring(18, 20).toInt());
    Serial.println(F("Heure reglee."));
  } else if (c == 'J') {
    journalAfficher();
  } else if (c == 'E') {
    journalEffacer();
    Serial.println(F("Journal efface."));
  }
}

// =====================================================================
//  BOUTONS (anti-rebond, appui court = 1, appui long 2 s = 2)
// =====================================================================
struct Bouton {
  byte pin; bool actifHaut;
  bool stable, dernier, longFait;
  unsigned long tChange, tAppui;
};
Bouton bBleu = {PIN_BLEU, true, false, false, false, 0, 0};
Bouton b4    = {PIN_BOUTON4, false, false, false, false, 0, 0};
Bouton bMode = {PIN_MODE, false, false, false, false, 0, 0};

byte lireBouton(Bouton &b) {
  bool lu = (digitalRead(b.pin) == HIGH) == b.actifHaut;
  if (lu != b.dernier) { b.dernier = lu; b.tChange = millis(); }
  byte ev = 0;
  if (millis() - b.tChange > 30 && lu != b.stable) {
    b.stable = lu;
    if (b.stable) { b.tAppui = millis(); b.longFait = false; }
    else if (!b.longFait) ev = 1;
  }
  if (b.stable && !b.longFait && millis() - b.tAppui >= 2000) { b.longFait = true; ev = 2; }
  return ev;
}

void messageProfil();   // définie plus bas (section ECRAN)

void lireMode() {
  byte evM = lireBouton(bMode);
  if (BOUTONS_6P_ACCROCHAGE) visite = bMode.stable;   // interrupteur : on lit sa position
  else if (evM) visite = !visite;                      // bouton simple : chaque appui inverse
}

// =====================================================================
//  LED
// =====================================================================
void ledEcrire(bool v, bool o, bool r) {
  digitalWrite(PIN_LED_R, r);
  if (NB_LED == 3) { digitalWrite(PIN_LED_O, o); digitalWrite(PIN_LED_V, v); }
}
void ledMaj() {
  unsigned long t = millis();
  bool lent = (t / 500) % 2, rapide = (t / 125) % 2;
  if (NB_LED == 1) {                      // éteinte = sain, clignote = attention, fixe = risque
    bool on = (ledEtat == 1) ? lent : (ledEtat == 2) ? true : (ledEtat == 3) ? rapide : false;
    ledEcrire(false, false, on);
  } else {
    if (ledEtat == 0) ledEcrire(true, false, false);
    else if (ledEtat == 1) ledEcrire(false, true, false);
    else if (ledEtat == 2) ledEcrire(false, false, true);
    else if (ledEtat == 3) ledEcrire(rapide, rapide, rapide);
    else ledEcrire(false, false, false);
  }
}

// =====================================================================
//  ECRAN 16x2
// =====================================================================
void ecranInit() {
#if ECRAN_I2C
  lcd.init();
  lcd.backlight();
#else
  lcd.begin(16, 2);
#endif
}
void ecranOn() {
  if (!ecranAllume) {
    lcd.display();
#if ECRAN_I2C
    lcd.backlight();
#endif
    ecranAllume = true;
  }
  tVeille = millis();
}
void ecranOff() {
  lcd.noDisplay();
#if ECRAN_I2C
  lcd.noBacklight();
#endif
  ecranAllume = false;
}
void ligne2() { lcd.setCursor(0, 1); }

void afficherPret() {
  lcd.clear();
  lcd.print(F("Zone ")); lcd.print(zone); lcd.print(F(": plaquez"));
  ligne2(); lcd.print(F("Bleu = mesurer"));
}
void afficherMesure() {
  lcd.clear();
  lcd.print(F("Mesure zone ")); lcd.print(zone);
  ligne2(); lcd.print(F("Ne bougez pas"));
}
void afficherBarre(unsigned long debut) {
  byte k = min(10UL, (millis() - debut) * 10 / 8000UL);
  ligne2(); lcd.print('[');
  for (byte i = 0; i < 10; i++) lcd.print(i < k ? '#' : ' ');
  lcd.print(F("]     "));
}
void afficherResultat() {
  lcd.clear();
  if (page == 0) {
    lcd.print('Z'); lcd.print(zoneRes); lcd.print(' '); lcd.print(nomNiveau(niveau));
    ligne2(); lcd.print(F("Surf ")); lcd.print((int)(hrSurf + 0.5)); lcd.print(F("% Cap ")); lcd.print((int)(capPct + 0.5));
  } else {
    lcd.print(F("Mur ")); lcd.print(tMur, 1); lcd.print(F(" Air ")); lcd.print(tAir, 0);
    ligne2(); lcd.print(F("HR air ")); lcd.print((int)(hrAir + 0.5)); lcd.print('%');
  }
}
byte noteSur10() {
  byte n = nOK + nAtt + nRis;
  if (n == 0) return 0;
  return (byte)((10.0 * (nOK + 0.5 * nAtt)) / n + 0.5);
}
void afficherBilan() {
  lcd.clear();
  if (zone == 1) {
    lcd.print(F("Aucune zone"));
    ligne2(); lcd.print(F("mesuree"));
    return;
  }
  lcd.print(F("Note ")); lcd.print(noteSur10()); lcd.print(F("/10 "));
  lcd.print(zone - 1); lcd.print('z');
  ligne2(); lcd.print(F("S")); lcd.print(nOK); lcd.print(F(" A")); lcd.print(nAtt); lcd.print(F(" R")); lcd.print(nRis);
  }
void afficherContinu() {
  lcd.clear();
  if (!dejaMesure) { lcd.print(F("MODE CONTINU")); ligne2(); lcd.print(F("1re mesure...")); return; }
  if (page == 0) {
    lcd.print(nomNiveau(niveauRisque()));
    if (sensible) { lcd.setCursor(14, 0); lcd.print(F("PS")); }
    ligne2(); lcd.print(nomConseil());
  } else if (page == 1) {
    lcd.print(F("Mur ")); lcd.print(tMur, 1); lcd.print(F(" Air ")); lcd.print(tAir, 0);
    ligne2(); lcd.print(F("HR ")); lcd.print((int)(hrAir + 0.5)); lcd.print(F("% Surf ")); lcd.print((int)(hrSurf + 0.5)); lcd.print('%');
  } else if (page == 2) {
    if (sondeOk) { lcd.print(F("Dehors ")); lcd.print(tExt, 1); lcd.print(F(" C")); }
    else lcd.print(F("Sonde ext. abs."));
    ligne2();
    Date d;
    if (rtcLire(d)) { p2(lcd, d.jour); lcd.print('/'); p2(lcd, d.mois); lcd.print(' '); p2(lcd, d.h); lcd.print(':'); p2(lcd, d.m); }
    else lcd.print(F("Horloge absente"));
  } else {
    if (acariens >= 1440) { lcd.print(F("Air trop humide")); ligne2(); lcd.print(F("(acariens)")); }
    else { lcd.print(F("Air de la piece")); ligne2(); lcd.print(F("correct")); }
  }
}
void messageProfil() {
  ecranOn();
  lcd.clear();
  lcd.print(F("Profil"));
  ligne2(); lcd.print(sensible ? F("SENSIBLE") : F("NORMAL"));
  finMessage = millis() + 1500;
}

// =====================================================================
//  MESURE (non bloquante) : 3 s d'attente, puis 10 lectures sur 5 s
// =====================================================================
unsigned long mDebut, mDernier;
byte mN, mNAir, mNMur;
float sMur, sCap, sTair, sHr;

void demarrerMesure() {
  mDebut = millis(); mDernier = 0;
  mN = 0; mNAir = 0; mNMur = 0;
  sMur = 0; sCap = 0; sTair = 0; sHr = 0;
  sonde.requestTemperatures();          // la sonde extérieure mesure pendant ce temps
}
float lireCapPct() {
  int brut = analogRead(PIN_CAP);
  return constrain(map(brut, CAP_SEC, CAP_HUMIDE, 0, 100), 0, 100);
}
bool mesureTick() {
  unsigned long now = millis();
  if (now - mDebut < 3000UL) return false;
  if (mN == 0 || now - mDernier >= 500UL) {
    mDernier = now;
    mN++;
    sCap += lireCapPct();
    if (mlxOk) {
      float m = mlx.readObjectTempC();
      if (!isnan(m) && m > -40 && m < 80) { sMur += m; mNMur++; }
    }
    if (shtOk) {
      float t = sht.readTemperature(), h = sht.readHumidity();
      if (!isnan(t) && !isnan(h)) { sTair += t; sHr += h; mNAir++; }
    }
  }
  if (mN < 10) return false;
  capPct = sCap / mN;
  murOk = mNMur > 0; if (murOk) tMur = sMur / mNMur;
  airOk = mNAir > 0; if (airOk) { tAir = sTair / mNAir; hrAir = sHr / mNAir; }
  tExt = sonde.getTempCByIndex(0);
  sondeOk = (tExt != DEVICE_DISCONNECTED_C);
  return true;
}
void debugSerie() {
  Serial.print(visite ? F("VISITE") : F("CONTINU"));
  Serial.print(F(" | Mur ")); Serial.print(tMur, 1);
  Serial.print(F(" | Air ")); Serial.print(tAir, 1); Serial.print(F("C ")); Serial.print(hrAir, 0);
  Serial.print(F("% | Surface ")); Serial.print(hrSurf, 0);
  Serial.print(F("% | Cap ")); Serial.print(capPct, 0);
  Serial.print(F("% | Dehors ")); if (sondeOk) Serial.print(tExt, 1); else Serial.print(F("absente"));
  Serial.print(F(" | Niveau ")); Serial.print(nomNiveau(visite ? niveau : niveauRisque()));
  Serial.print(F(" | Conseil ")); Serial.println(nomConseil());
}

// Appelée quand une mesure est terminée
void finMesure() {
  if (!airOk || !murOk) {
    lcd.clear();
    lcd.print(F("ERREUR capteur"));
    ligne2(); lcd.print(!airOk ? F("air (SHT31)") : F("mur (MLX90614)"));
    Serial.println(F("Erreur capteur : voir Test 4"));
    ledEtat = 4;
    etat = visite ? E_PRET : E_ATTENTE;
    return;
  }
  hrSurf = hrSurface(tAir, hrAir, tMur);
  calculerConseil();
  dejaMesure = true;
  page = 0;
  if (visite) {
    niveau = niveauDe(hrSurf);
    if (capPct >= SEUIL_CAP && niveau < 2) niveau++;     // mur déjà humide : + 1 cran
    if (niveau == 0) nOK++; else if (niveau == 1) nAtt++; else nRis++;
    zoneRes = zone; zone++;
    ledEtat = niveau;
    etat = E_RESULTAT;
    afficherResultat();
  } else {
    float so = sensible ? 65 : 70, sr = sensible ? 75 : 80;
    if (hrSurf >= sr) risque += 10 * ECHELLE;            // 10 min de plus à risque
    else if (hrSurf < so) risque -= 5 * ECHELLE;         // le mur sèche
    risque = constrain(risque, 0, 5000);
    float sa = sensible ? 55 : 60;                       // acariens : air trop humide
    if (hrAir > sa) acariens += 10 * ECHELLE;
    else if (hrAir < sa - 5) acariens -= 5 * ECHELLE;
    acariens = constrain(acariens, 0, 5000);
    byte n = niveauRisque();
    if (n > niveauPrec) journalAjouter(n == 2 ? T_ROUGE : T_ORANGE);   // nouvelle alerte
    niveauPrec = n;
    ledEtat = n;
    etat = E_ATTENTE;
    if (ecranAllume) afficherContinu();
  }
  debugSerie();
}

// =====================================================================
//  MODE VISITE
// =====================================================================
void nouvelleVisite() {
  zone = 1; zoneRes = 0; nOK = 0; nAtt = 0; nRis = 0;
}
void gererVisite(byte ev, byte ev4) {
  switch (etat) {
    case E_STAB: {                          // les capteurs s'adaptent à la pièce
      static unsigned long derniereSec = 0;
      unsigned long ecoule = millis() - tEtat;
      if (ecoule >= STAB_MS) { etat = E_PRET; afficherPret(); }
      else if (millis() - derniereSec >= 1000) {
        derniereSec = millis();
        lcd.clear(); lcd.print(F("MODE VISITE"));
        ligne2(); lcd.print(F("Patientez ")); lcd.print((STAB_MS - ecoule) / 1000UL); lcd.print(F(" s"));
      }
      break;
    }
    case E_PRET:
      if (ev == 1) { etat = E_MESURE; ledEtat = 3; demarrerMesure(); afficherMesure(); }
      else if (ev == 2) { etat = E_BILAN; ledEtat = 4; afficherBilan(); }
      break;
    case E_MESURE:
      afficherBarre(mDebut);
      if (mesureTick()) finMesure();
      break;
    case E_RESULTAT:
      if (ev4 == 1) { page = (page + 1) % 2; afficherResultat(); }
      if (ev == 1) { ledEtat = 4; etat = E_PRET; afficherPret(); }
      else if (ev == 2) { ledEtat = 4; etat = E_BILAN; afficherBilan(); }
      break;
    case E_BILAN:
      if (ev == 1) { etat = E_PRET; afficherPret(); }
      else if (ev == 2) {                   // appui long : nouveau logement
        nouvelleVisite();
        lcd.clear(); lcd.print(F("Nouvelle visite"));
        delay(1000);
        etat = E_PRET; afficherPret();
      }
      break;
    default:
      etat = E_PRET; afficherPret();
  }
}

// =====================================================================
//  MODE CONTINU
// =====================================================================
void gererContinu(byte ev, byte ev4) {
  unsigned long now = millis();
  if (etat == E_MESURE) {
    if (mesureTick()) finMesure();
  } else if (premiere || now - derniereMesure >= INTERVALLE_MS) {
    premiere = false;
    derniereMesure = now;
    etat = E_MESURE;
    demarrerMesure();
  }
  if (ev == 1 || ev4 == 1) {               // appui court : rallumer / page suivante
    if (!ecranAllume) ecranOn();
    else if (ev4 == 1) { page = (page + 1) % 4; tVeille = now; }
    else tVeille = now;
    afficherContinu();
  } else if (ev == 2) {                     // appui long : "je respire mal"
    ecranOn();
    lcd.clear();
    if (dejaMesure) { journalAjouter(T_SYMPTOME); lcd.print(F("Note : je")); ligne2(); lcd.print(F("respire mal")); }
    else { lcd.print(F("Attendez la")); ligne2(); lcd.print(F("1re mesure")); }
    finMessage = now + 2000;
  }
  if (finMessage != 0 && now > finMessage) { finMessage = 0; afficherContinu(); }
  if (ecranAllume && now - tVeille >= VEILLE_MS) ecranOff();
}

// =====================================================================
//  CHANGEMENT DE MODE
// =====================================================================
void changerMode() {
  ecranOn();
  ledEtat = 4;
  page = 0;
  if (visite) {
    nouvelleVisite();
    etat = E_STAB;
    tEtat = millis();
  } else {
    premiere = true;
    etat = E_ATTENTE;
    afficherContinu();
  }
  Serial.println(visite ? F("Mode VISITE") : F("Mode CONTINU"));
}

// =====================================================================
//  SETUP / LOOP
// =====================================================================
void setup() {
  Serial.begin(9600);
  Serial.setTimeout(50);
  pinMode(PIN_BLEU, INPUT);
  pinMode(PIN_MODE, INPUT_PULLUP);
  pinMode(PIN_BOUTON4, INPUT_PULLUP);
  pinMode(PIN_LED_R, OUTPUT);
  if (NB_LED == 3) { pinMode(PIN_LED_O, OUTPUT); pinMode(PIN_LED_V, OUTPUT); }

  ecranInit();
  lcd.print(F("HumiDetect"));
  ligne2(); lcd.print(F("Groupe 2"));

  Wire.begin();
  mlxOk = mlx.begin();
  shtOk = sht.begin(0x44);
  rtcOk = rtcDemarrer();
  sonde.begin();
  sonde.setWaitForConversion(false);       // la sonde ne bloque pas le programme

  Serial.println(F("HumiDetect - Groupe 2"));
  Serial.print(F("Infrarouge : ")); Serial.println(mlxOk ? F("ok") : F("ABSENT"));
  Serial.print(F("SHT31      : ")); Serial.println(shtOk ? F("ok") : F("ABSENT"));
  Serial.print(F("Horloge    : ")); Serial.println(rtcOk ? F("ok") : F("ABSENTE"));
  Serial.print(F("Sonde ext. : ")); Serial.println(sonde.getDeviceCount() > 0 ? F("ok") : F("absente"));
  Serial.println(F("Commandes : H2026-11-13 15:30:00 (heure), J (journal), E (effacer)"));

  // Petit test de la LED au démarrage
  for (byte i = 0; i < 3; i++) { ledEcrire(true, true, true); delay(200); ledEcrire(false, false, false); delay(200); }
  delay(800);

  // Position du bouton de mode au démarrage
  bMode.stable = bMode.dernier = (digitalRead(PIN_MODE) == LOW);
  if (BOUTONS_6P_ACCROCHAGE) visite = bMode.stable;
  visitePrec = visite;
  changerMode();
}

void loop() {
  lireCommande();
  byte ev = lireBouton(bBleu);
  byte ev4 = lireBouton(b4);
  lireMode();
  if (ev4 == 2) { sensible = !sensible; messageProfil(); ev4 = 0; }   // appui long : profil sensible
  if (visite != visitePrec) { visitePrec = visite; changerMode(); }
  if (visite) {
    if (finMessage != 0 && millis() > finMessage) {   // fin du message "Profil"
      finMessage = 0;
      if (etat == E_PRET) afficherPret();
      else if (etat == E_RESULTAT) afficherResultat();
      else if (etat == E_BILAN) afficherBilan();
    }
    gererVisite(ev, ev4);
  } else {
    gererContinu(ev, ev4);
  }
  ledMaj();
}
