/* =====================================================================
   HackTime - Demi-scénario Arduino : « Sonnerie des compétitions »  (OUTPUT)

   L'application Qt lit le planning des compétitions dans Oracle (tables
   COMPETITION et PLANNING) et surveille l'heure avec un chronomètre.
   Quand un créneau commence ou se termine, Qt envoie UNE lettre + '\n' (9600 bauds) :

     D   début de compétition / de créneau  -> 1 bip LONG et AIGU   (1500 Hz, 1 s)
     F   fin de compétition / de créneau    -> 2 bips COURTS et GRAVES (500 Hz, 2 x 0,3 s)
     T   test du buzzer                     -> 1 bip très court

   Les deux sons diffèrent par le NOMBRE de bips, la DURÉE et la TONALITÉ :
   ils restent reconnaissables avec un buzzer actif comme avec un buzzer passif.

   Câblage (un seul composant) :  Buzzer : patte + -> D8 ,  patte - -> GND
   ===================================================================== */

const int BUZZER = 8;
String recu;

void bip(int frequence, int duree, int pause) {
  tone(BUZZER, frequence, duree);
  delay(duree + pause);
}

void jouer(char code) {
  switch (code) {
    case 'D':                       // début : 1 bip long, aigu
      bip(1500, 1000, 0);
      break;
    case 'F':                       // fin : 2 bips courts, graves
      bip(500, 300, 200);
      bip(500, 300, 0);
      break;
    case 'T':                       // test
      bip(1000, 100, 0);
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
