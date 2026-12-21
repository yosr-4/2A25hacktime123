/* =====================================================================
   HackTime - Scénario Arduino du module « Gestion des compétitions »
   « Borne de la compétition en cours »
   Matériel : Arduino Uno + LCD Keypad Shield 1602 enfiché dessus + câble USB (aucun fil)

   L'application Qt lit Oracle (tables COMPETITION et PLANNING) et envoie un écran
   par jour de compétition. L'Arduino lit la ligne reçue sur le port série et l'affiche :
     ligne 1 = nom de la compétition + salle    ex. AI FOR GOODD - SALLE AMPHI 1
     ligne 2 = tout le planning du jour         ex. JOUR 1 : 9H OUVERTURE > 11H PAUSE CAFE > ...
   Une ligne de plus de 16 caractères défile en continu, de droite à gauche.

   Message reçu de Qt (une ligne terminée par '\n') :
     C|ligne1|ligne2

   Le shield relie l'écran aux broches : RS -> 8, E -> 9, D4..D7 -> 4..7
   (rétroéclairage -> 10, boutons -> A0 : non utilisés). Contraste : vis du potentiomètre bleu.
   Bibliothèque : « LiquidCrystal » (déjà incluse dans Arduino IDE).
   ===================================================================== */
#include <LiquidCrystal.h>

LiquidCrystal lcd(8, 9, 4, 5, 6, 7);   // RS, E, D4, D5, D6, D7 (LCD Keypad Shield)

const int LARGEUR = 16;
const unsigned long VITESSE = 250;    // ms entre deux décalages (même valeur que dans Qt)
const unsigned long ATTENTE = 1500;   // pause avant de commencer à défiler
const String ESPACE = "    ";         // blanc entre la fin et le début du texte qui défile

String recu;                          // message en cours de réception
String ligne1, ligne2;                // texte affiché
int pos1 = 0, pos2 = 0;               // position du défilement de chaque ligne
unsigned long dernierDecalage = 0, debutAffichage = 0;

// les 16 caractères visibles d'une ligne : défilement en boucle (texte + espace + texte)
String fenetre(const String &s, int pos) {
  if ((int)s.length() <= LARGEUR) {          // ligne courte : affichée telle quelle
    String f = s;
    while (f.length() < LARGEUR) f += ' ';
    return f;
  }
  String f;                                 // caractère par caractère (la Uno n'a que 2 Ko de mémoire)
  const int tour = s.length() + ESPACE.length();
  for (int i = 0; i < LARGEUR; i++) {
    const int k = (pos + i) % tour;
    f += (k < (int)s.length()) ? s.charAt(k) : ' ';
  }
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
  if (pos >= (int)(s.length() + ESPACE.length())) pos = 0;
}

// message de Qt : "C|ligne1|ligne2"
void traiter(const String &ligne) {
  if (ligne.length() == 0 || ligne.charAt(0) != 'C') return;
  const int p1 = ligne.indexOf('|');
  const int p2 = ligne.indexOf('|', p1 + 1);
  if (p1 < 0) return;
  ligne1 = (p2 > 0) ? ligne.substring(p1 + 1, p2) : ligne.substring(p1 + 1);
  ligne2 = (p2 > 0) ? ligne.substring(p2 + 1) : "";
  pos1 = 0;
  pos2 = 0;
  debutAffichage = millis();
  dessiner();
}

void setup() {
  Serial.begin(9600);
  recu.reserve(300);
  lcd.begin(16, 2);
  ligne1 = "HACKTIME";
  ligne2 = "EN ATTENTE PC...";
  dessiner();
}

void loop() {
  // lecture du port série jusqu'à la fin de ligne
  while (Serial.available()) {
    const char c = Serial.read();
    if (c == '\n') {
      recu.trim();
      traiter(recu);
      recu = "";
    } else if (recu.length() < 300) {
      recu += c;
    }
  }
  // défilement des lignes longues (après une petite attente pour lire le début)
  if (millis() - debutAffichage >= ATTENTE && millis() - dernierDecalage >= VITESSE) {
    dernierDecalage = millis();
    avancer(ligne1, pos1);
    avancer(ligne2, pos2);
    dessiner();
  }
}
