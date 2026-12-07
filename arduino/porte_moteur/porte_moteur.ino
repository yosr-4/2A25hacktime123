/* =====================================================================
   HackTime - Scénario Arduino du module « Gestion des équipes »
   PORTE D'ACCUEIL PAR CODE : clavier 4x4 (ENTRÉE) + servomoteur (SORTIE)

   1) Le participant tape son code personnel (6 chiffres) puis '#'.
      L'Arduino envoie à Qt, 9600 bauds, une ligne :   K|123456
   2) Qt vérifie le code dans Oracle (tables CODE_ACCES_PARTICIPANT, PARTICIPANT...)
      et répond par une ligne :
        R|OK|PRENOM NOM   -> le servomoteur ouvre la porte 5 secondes puis la referme
        R|KO              -> la porte reste fermée

   En plus, après chaque touche, la saisie en cours est envoyée (D|123) pour que
   Qt l'affiche en direct dans la fenêtre « Porte d'accueil ».

   Touches du clavier :
     0-9  saisir un chiffre (6 maximum)      *  effacer la saisie
     #    valider et envoyer le code         (saisie effacée seule après 10 s d'inactivité)

   Câblage :
     Clavier 4x4 : lignes   R1 -> D9 , R2 -> D8 , R3 -> D7 , R4 -> D6
                   colonnes C1 -> D5 , C2 -> D4 , C3 -> D3 , C4 -> D2
     Servomoteur SG90 : signal (orange/jaune) -> D10 , rouge -> 5V , marron -> GND
   Bibliothèques : « Keypad » (Mark Stanley / Alexander Brevig, à installer
   depuis Outils > Gérer les bibliothèques) et « Servo » (déjà incluse).
   ===================================================================== */
#include <Keypad.h>
#include <Servo.h>

// ----- ENTRÉE : clavier -----
const byte LIGNES = 4;
const byte COLONNES = 4;

char touches[LIGNES][COLONNES] = {
  { '1', '2', '3', 'A' },
  { '4', '5', '6', 'B' },
  { '7', '8', '9', 'C' },
  { '*', '0', '#', 'D' }
};

byte brochesLignes[LIGNES]     = { 9, 8, 7, 6 };
byte brochesColonnes[COLONNES] = { 5, 4, 3, 2 };

Keypad clavier = Keypad(makeKeymap(touches), brochesLignes, brochesColonnes, LIGNES, COLONNES);

String code = "";                                   // code en cours de saisie
const int LONGUEUR_CODE = 6;
const unsigned long DELAI_SAISIE = 10000;           // saisie abandonnée après 10 s sans touche
unsigned long derniereTouche = 0;

// ----- SORTIE : moteur de la porte -----
Servo moteur;
const byte BROCHE_MOTEUR = 10;
const int ANGLE_FERME = 0;
const int ANGLE_OUVERT = 90;
const unsigned long DUREE_OUVERTURE = 5000;         // porte ouverte 5 secondes

bool porteOuverte = false;
unsigned long heureOuverture = 0;
String ligneQt = "";                                // réponse de Qt en cours de réception

// Envoie la saisie en cours à Qt (affichage en direct) : "D|123\n", ou "D|" quand elle est effacée.
void envoyerSaisie() {
  Serial.print("D|");
  Serial.println(code);
}

void ouvrirPorte() {
  moteur.write(ANGLE_OUVERT);
  porteOuverte = true;
  heureOuverture = millis();
}

void fermerPorte() {
  moteur.write(ANGLE_FERME);
  porteOuverte = false;
}

// R|OK|... ouvre la porte, R|KO la laisse fermée.
void traiterReponse(const String &ligne) {
  if (ligne.startsWith("R|OK")) ouvrirPorte();
  else if (ligne.startsWith("R|KO")) fermerPorte();
}

// Lecture non bloquante de la réponse de Qt (ligne terminée par '\n').
void lireReponseQt() {
  while (Serial.available() > 0) {
    const char c = Serial.read();
    if (c == '\n') {
      ligneQt.trim();
      if (ligneQt.length() > 0) traiterReponse(ligneQt);
      ligneQt = "";
    } else if (c != '\r' && ligneQt.length() < 60) {
      ligneQt += c;
    }
  }
}

void setup() {
  Serial.begin(9600);
  moteur.attach(BROCHE_MOTEUR);
  fermerPorte();                                    // la porte démarre fermée
}

void loop() {
  lireReponseQt();                                  // réponse de Qt (ouvrir / refuser)

  // refermer la porte automatiquement après 5 secondes
  if (porteOuverte && millis() - heureOuverture >= DUREE_OUVERTURE) fermerPorte();

  // saisie abandonnée : on efface
  if (code.length() > 0 && millis() - derniereTouche >= DELAI_SAISIE) {
    code = "";
    envoyerSaisie();
  }

  const char c = clavier.getKey();
  if (c == NO_KEY) return;
  derniereTouche = millis();

  if (c >= '0' && c <= '9') {
    if (code.length() >= LONGUEUR_CODE) code = "";   // code plein : on repart d'une saisie neuve
    code += c;
    envoyerSaisie();
  } else if (c == '*') {
    code = "";                                      // effacer
    envoyerSaisie();
  } else if (c == '#') {
    if (code.length() > 0) {
      Serial.print("K|");
      Serial.println(code);                         // envoi à Qt : "K|123456\n"
    }
    code = "";                                      // prêt pour le participant suivant
    envoyerSaisie();
  }
}
