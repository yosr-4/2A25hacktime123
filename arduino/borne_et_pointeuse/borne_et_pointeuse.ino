/* =====================================================================
   HackTime - Carte Arduino commune à deux scénarios (un seul Arduino Uno)

   1) Module « Gestion des compétitions » : borne de la compétition en cours
      (LCD Keypad Shield 1602). Qt lit Oracle et envoie un écran par jour de compétition :
        C|ligne1|ligne2
        ligne 1 = nom de la compétition + salle   ex. AI FOR GOODD - SALLE AMPHI 1
        ligne 2 = tout le planning du jour         ex. JOUR 1 : 9H OUVERTURE > 11H PAUSE CAFE > ...
      Une ligne de plus de 16 caractères défile en continu (en boucle).

   2) Module « Gestion des employés » : pointeuse à badge RFID (lecteur RC522)
      Arduino -> Qt : BADGE:0A 1B 2C 3D     un badge passé sur le lecteur
      Qt -> Arduino : B|ligne1|ligne2       réponse affichée 4 s sur le LCD
                                            (ex. DEBUT 08:12 / YOSR YOSR), puis la
                                            borne reprend son dernier écran
      1er passage du badge = début du service, 2e passage = fin du service
      (enregistrés par Qt dans la table POINTAGE d'Oracle).

   Broches utilisées
     LCD Keypad Shield (enfiché, aucun fil) : RS 8, E 9, D4..D7 -> 4..7,
                                              rétroéclairage 10, boutons A0
     Lecteur RC522 (7 fils) : SDA -> 2   SCK -> 13   MOSI -> 11   MISO -> 12
                              RST -> 3   GND -> GND  3.3V -> 3.3V   (IRQ : rien)
     ATTENTION : le RC522 s'alimente en 3.3V, jamais en 5V.

   Bibliothèques : « LiquidCrystal » (incluse dans Arduino IDE)
                   « MFRC522 » de GithubCommunity (Gestionnaire de bibliothèques)
   ===================================================================== */
#include <LiquidCrystal.h>
#include <SPI.h>
#include <MFRC522.h>

LiquidCrystal lcd(8, 9, 4, 5, 6, 7);   // RS, E, D4, D5, D6, D7 (LCD Keypad Shield)

const int RC522_SDA = 2;              // broches libres (le shield utilise 4 à 10)
const int RC522_RST = 3;
MFRC522 lecteur(RC522_SDA, RC522_RST);

const int LARGEUR = 16;
const unsigned long VITESSE = 250;    // ms entre deux décalages (même valeur que dans Qt)
const unsigned long ATTENTE = 1500;   // pause avant de commencer à défiler
const int ESPACE = 4;                 // blancs entre la fin et le début d'un texte qui défile
const int TAILLE_MAX = 300;           // longueur max d'un message reçu de Qt
const unsigned long DUREE_BADGE = 4000;    // message du badge affiché 4 s
const unsigned long ANTI_REBOND = 2500;    // même badge ignoré pendant 2,5 s

String recu;                          // message en cours de réception
String ligne1, ligne2;                // texte affiché
String borne1, borne2;                // dernier écran de la borne (restauré après un badge)
int pos1 = 0, pos2 = 0;               // position du défilement de chaque ligne
unsigned long dernierDecalage = 0;
unsigned long debutAffichage = 0;     // moment où l'écran actuel a été affiché
unsigned long finMessageBadge = 0;    // 0 = la borne affiche ses écrans
String dernierBadge;
unsigned long dernierPassage = 0;

// ----------------------------------------------------------------- LCD
// les 16 caractères visibles d'une ligne
// ligne courte : affichée telle quelle ; ligne longue : défilement en boucle « texte    texte »
// (caractère par caractère, sans recopier le texte : la Uno n'a que 2 Ko de mémoire)
String fenetre(const String &s, int pos) {
  String f;
  if ((int)s.length() <= LARGEUR) {
    f = s;
  } else {
    const int tour = s.length() + ESPACE;
    for (int i = 0; i < LARGEUR; i++) {
      const int k = (pos + i) % tour;
      f += (k < (int)s.length()) ? s.charAt(k) : ' ';
    }
  }
  while (f.length() < LARGEUR) f += ' ';
  return f;
}

void dessiner() {
  lcd.setCursor(0, 0);
  lcd.print(fenetre(ligne1, pos1));
  lcd.setCursor(0, 1);
  lcd.print(fenetre(ligne2, pos2));
}

// décale une ligne longue d'un caractère ; après un tour complet, on recommence
void avancer(const String &s, int &pos) {
  if ((int)s.length() <= LARGEUR) return;
  pos++;
  if (pos >= (int)s.length() + ESPACE) pos = 0;
}

void afficher(const String &l1, const String &l2) {
  ligne1 = l1;
  ligne2 = l2;
  pos1 = 0;
  pos2 = 0;
  debutAffichage = millis();
  dessiner();
}

// ----------------------------------------------------------------- messages de Qt
// "C|ligne1|ligne2" (borne des compétitions) ou "B|ligne1|ligne2" (pointage)
void traiter(const String &ligne) {
  if (ligne.length() < 2) return;
  const char type = ligne.charAt(0);
  if (type != 'C' && type != 'B') return;
  const int p1 = ligne.indexOf('|');
  const int p2 = ligne.indexOf('|', p1 + 1);
  if (p1 < 0) return;
  const String l1 = (p2 > 0) ? ligne.substring(p1 + 1, p2) : ligne.substring(p1 + 1);
  const String l2 = (p2 > 0) ? ligne.substring(p2 + 1) : "";

  if (type == 'C') {                  // écran de la borne : gardé, affiché sauf pendant un badge
    borne1 = l1;
    borne2 = l2;
    if (finMessageBadge == 0) afficher(borne1, borne2);
  } else {                            // réponse du pointage : prioritaire pendant 4 s
    finMessageBadge = millis() + DUREE_BADGE;
    afficher(l1, l2);
  }
}

// ----------------------------------------------------------------- lecteur RFID
void lireBadge() {
  if (!lecteur.PICC_IsNewCardPresent() || !lecteur.PICC_ReadCardSerial()) return;

  String uid;
  for (byte i = 0; i < lecteur.uid.size; i++) {
    if (i > 0) uid += ' ';
    if (lecteur.uid.uidByte[i] < 0x10) uid += '0';
    uid += String(lecteur.uid.uidByte[i], HEX);
  }
  uid.toUpperCase();
  lecteur.PICC_HaltA();
  lecteur.PCD_StopCrypto1();

  // badge laissé sur le lecteur : un seul passage
  if (uid == dernierBadge && millis() - dernierPassage < ANTI_REBOND) return;
  dernierBadge = uid;
  dernierPassage = millis();

  Serial.print("BADGE:");
  Serial.println(uid);
  // en attendant la réponse de Qt
  finMessageBadge = millis() + DUREE_BADGE;
  afficher("BADGE LU...", uid);
}

void setup() {
  Serial.begin(9600);
  lcd.begin(16, 2);
  borne1 = "HACKTIME";
  borne2 = "EN ATTENTE PC...";
  afficher(borne1, borne2);

  SPI.begin();                        // 11, 12, 13 (+ 10 en sortie : rétroéclairage allumé)
  lecteur.PCD_Init();
  const byte version = lecteur.PCD_ReadRegister(MFRC522::VersionReg);
  if (version == 0x00 || version == 0xFF) {   // lecteur absent ou mal câblé
    Serial.println("ERREUR_RC522");
    finMessageBadge = millis() + DUREE_BADGE;
    afficher("RC522 ABSENT", "VERIFIER CABLES");
  }
}

void loop() {
  // messages de Qt (une ligne terminée par '\n')
  while (Serial.available()) {
    const char c = Serial.read();
    if (c == '\n') {
      recu.trim();
      traiter(recu);
      recu = "";
    } else if ((int)recu.length() < TAILLE_MAX) {
      recu += c;
    }
  }

  lireBadge();

  // fin du message du badge : la borne reprend son dernier écran
  if (finMessageBadge != 0 && (long)(millis() - finMessageBadge) >= 0) {
    finMessageBadge = 0;
    afficher(borne1, borne2);
  }

  // défilement des lignes longues (après une petite attente pour lire le début)
  if (millis() - debutAffichage >= ATTENTE && millis() - dernierDecalage >= VITESSE) {
    dernierDecalage = millis();
    avancer(ligne1, pos1);
    avancer(ligne2, pos2);
    dessiner();
  }
}
