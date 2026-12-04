/* =====================================================================
   HackTime - Scénario Arduino du module « Gestion des compétitions »
   « Borne de la compétition en cours »  (LCD 16x2 classique, 16 broches, sans bouton)

   L'application Qt lit le planning dans la base Oracle (table PLANNING)
   et envoie un écran toutes les 5 secondes. L'Arduino lit la ligne reçue
   sur le port série et l'affiche :
     ligne 1 = nom de la compétition en cours    ex. AI FOR GOODD
     ligne 2 = planning d'un jour                ex. JOUR 1 CODING SALLE B1 9H-17H
               5 s plus tard                     ex. JOUR 2 PITCH SALLE AMPHI 3 10H-18H
   Une ligne de plus de 16 caractères défile de droite à gauche.

   Message reçu de Qt (une ligne terminée par '\n') :
     C|ligne1|ligne2      afficher deux lignes

   Câblage (LCD 16x2 sans module I2C, mode 4 bits) :
     1 VSS -> GND          2 VDD -> 5V          3 V0 -> GND par une résistance ~1 kohm
                                                     (ou milieu d'un potentiomètre 10 kohm)
     4 RS  -> D12          5 RW  -> GND         6 E  -> D11
     7..10 D0..D3 : non branchées
     11 D4 -> D5           12 D5 -> D4          13 D6 -> D3          14 D7 -> D2
     15 A  -> 5V par une résistance 220 ohm     16 K  -> GND
   Bibliothèque : « LiquidCrystal » (déjà incluse dans Arduino IDE).
   ===================================================================== */
#include <LiquidCrystal.h>

LiquidCrystal lcd(12, 11, 5, 4, 3, 2);   // RS, E, D4, D5, D6, D7

const int LARGEUR = 16;
const int PAUSE = 3;                  // pas d'attente au début et à la fin du défilement
const unsigned long VITESSE = 180;    // ms entre deux décalages (une ligne défile en moins de 5 s)

String recu;                          // message en cours de réception
String ligne1, ligne2;                // texte affiché
int pos1 = 0, pos2 = 0;               // position du défilement de chaque ligne
unsigned long dernierDecalage = 0;

// les 16 caractères visibles d'une ligne, à partir de la position pos
String fenetre(const String &s, int pos) {
  if (pos < 0) pos = 0;
  String f = s.substring(pos, pos + LARGEUR);
  while (f.length() < LARGEUR) f += ' ';
  return f;
}

void dessiner() {
  lcd.setCursor(0, 0);
  lcd.print(fenetre(ligne1, pos1));
  lcd.setCursor(0, 1);
  lcd.print(fenetre(ligne2, pos2));
}

// ligne trop longue : un caractère de plus vers la gauche, puis on recommence
void avancer(const String &s, int &pos) {
  if ((int)s.length() <= LARGEUR) return;
  pos++;
  if (pos > (int)s.length() - LARGEUR + PAUSE) pos = -PAUSE;
}

// traite un message de Qt : "C|ligne1|ligne2"
void traiter(const String &ligne) {
  if (ligne.length() == 0 || ligne.charAt(0) != 'C') return;
  const int p1 = ligne.indexOf('|');
  const int p2 = ligne.indexOf('|', p1 + 1);
  if (p1 < 0) return;
  ligne1 = (p2 > 0) ? ligne.substring(p1 + 1, p2) : ligne.substring(p1 + 1);
  ligne2 = (p2 > 0) ? ligne.substring(p2 + 1) : "";
  pos1 = -PAUSE;
  pos2 = -PAUSE;
  dessiner();
}

void setup() {
  Serial.begin(9600);
  lcd.begin(16, 2);
  ligne1 = "HACKTIME";
  ligne2 = "EN ATTENTE PC...";
  dessiner();
}

void loop() {
  // lecture du port série : on garde les caractères jusqu'à la fin de ligne
  while (Serial.available()) {
    const char c = Serial.read();
    if (c == '\n') {
      recu.trim();
      traiter(recu);
      recu = "";
    } else if (recu.length() < 100) {
      recu += c;
    }
  }
  // défilement des lignes longues
  if (millis() - dernierDecalage >= VITESSE) {
    dernierDecalage = millis();
    avancer(ligne1, pos1);
    avancer(ligne2, pos2);
    dessiner();
  }
}
