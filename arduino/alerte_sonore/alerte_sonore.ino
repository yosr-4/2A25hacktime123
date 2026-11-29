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
