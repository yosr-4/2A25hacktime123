/* =====================================================================
   HackTime - Demi-scénario Arduino du module « Gestion des participants »
   « Alerte sonore d'engagement »  (scénario de type OUTPUT : Qt -> Arduino)

   L'application Qt lit la base Oracle (table PARTICIPANT), calcule le score
   d'engagement de chaque participant et envoie à la carte un code d'une lettre.
   Le BUZZER joue alors un son différent selon la situation.
   Aucune LED, aucun écran : seul le buzzer réagit aux données de la base.

   Messages Qt -> Arduino (une lettre suivie de '\n', 9600 bauds) :
     N   nouveau participant ajouté          -> 1 bip court
     V   participant passé « Validé »        -> mélodie montante (3 notes)
     O   tous les participants sont engagés  -> 2 notes douces
     W   participants « À surveiller »       -> 2 bips moyens
     R   participants « À risque / Inactif » -> alarme : 3 bips longs graves

   Sonnerie des compétitions (début d'un créneau selon son type) :
     D travail   A atelier   M formation   B pause   E repas   C cérémonie
     F fin d'un créneau      P chronomètre en pause      T test

   Câblage (un seul composant) :
     Buzzer : patte + -> D8 ,  patte - -> GND
   ===================================================================== */

const int BUZZER = 8;
String recu;

void note(int frequence, int duree, int pause) {
  tone(BUZZER, frequence, duree);
  delay(duree + pause);
}

void jouer(char code) {
  switch (code) {
    case 'N':                                   // nouveau : 1 bip court
      note(1500, 120, 0);
      break;
    case 'V':                                   // validé : do - mi - sol
      note(523, 150, 40); note(659, 150, 40); note(784, 350, 0);
      break;
    case 'O':                                   // tout va bien : 2 notes douces
      note(660, 180, 60); note(880, 260, 0);
      break;
    case 'W':                                   // à surveiller : 2 bips moyens
      for (int i = 0; i < 2; ++i) note(1000, 250, 150);
      break;
    case 'R':                                   // à risque : alarme grave
      for (int i = 0; i < 3; ++i) note(250, 500, 150);
      break;

    // ---- Sonnerie des compétitions (planning) ----
    case 'D':                       // début : 1 bip long, aigu
      note(1500, 1000, 0);
      break;
    case 'A':                       // ATELIER : 3 moyens
      for (int k = 0; k < 3; k++) note(1200, 500, 200);
      break;
    case 'M':                       // FORMATION : 1 long + 1 court
      note(1000, 900, 200);
      note(1800, 150, 0);
      break;
    case 'B':                       // activité PAUSE du planning : 4 moyens
      for (int k = 0; k < 4; k++) note(2000, 250, 200);
      break;
    case 'E':                       // REPAS : 5 très courts
      for (int k = 0; k < 5; k++) note(1700, 80, 100);
      break;
    case 'C':                       // CEREMONIE : 2 courts + 1 long, qui monte
      note(800, 150, 150);
      note(1200, 150, 150);
      note(1800, 1000, 0);
      break;
    case 'F':                       // fin : 2 bips courts, graves
      note(500, 300, 200);
      note(500, 300, 0);
      break;
    case 'P':                       // pause : 3 bips très courts (différent de D et de F)
      note(800, 80, 70);
      note(800, 80, 70);
      note(800, 80, 0);
      break;
    case 'T':                       // test
      note(1000, 100, 0);
      break;
  }
}

void setup() {
  Serial.begin(9600);
  pinMode(BUZZER, OUTPUT);
}

void loop() {
  while (Serial.available() > 0) {
    const char c = Serial.read();
    if (c == '\n') {
      if (recu.length() > 0) jouer(recu.charAt(0));
      recu = "";
    } else if (c != '\r') {
      recu += c;
    }
  }
}
