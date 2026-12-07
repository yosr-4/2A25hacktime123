/* =====================================================================
   HackTime - Scénario Arduino du module « Gestion des compétitions »
   « Borne de la compétition en cours »  (LCD Keypad Shield 1602, sans fil)

   L'application Qt lit le planning dans la base Oracle (table PLANNING)
   et envoie un écran toutes les 5 secondes. L'Arduino lit la ligne reçue
   sur le port série et l'affiche :
     ligne 1 = nom de la compétition en cours    ex. AI FOR GOODD
     ligne 2 = planning d'un jour                ex. JOUR 1 LANCEMENT SALLE AMPHI 1 9H-17H
               5 s plus tard                     ex. JOUR 2 CODING SALLE B1 9H-17H
   Une ligne de plus de 16 caractères défile de droite à gauche.

   Message reçu de Qt (une ligne terminée par '\n') :
     C|ligne1|ligne2      afficher deux lignes

   Matériel : Arduino Uno + LCD Keypad Shield 1602 enfiché dessus (aucun fil).
   Le shield relie l'écran aux broches : RS -> 8, E -> 9, D4..D7 -> 4..7,
   rétroéclairage -> 10 (laissé tel quel), boutons -> A0 (non utilisés).
   Contraste : petite vis du potentiomètre bleu sur le shield.
   Bibliothèque : « LiquidCrystal » (déjà incluse dans Arduino IDE).
   ===================================================================== */
#include <LiquidCrystal.h>

LiquidCrystal lcd(8, 9, 4, 5, 6, 7);   // RS, E, D4, D5, D6, D7 (LCD Keypad Shield)

const int LARGEUR = 16;
const int PAUSE = 3;                  // attente au début et à la fin du défilement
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
