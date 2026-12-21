#include "participantalerte.h"

AlerteSonore::AlerteSonore(QObject *parent)
    : QObject(parent)
{
}

bool AlerteSonore::connecter()
{
    if (m_arduino.estConnecte()) return true;
    const int r = m_arduino.connect_arduino();
    if (r != 0) {
        m_etat = (r == -1) ? "Buzzer non branché" : "Buzzer : port occupé";
        return false;
    }
    m_etat = "Buzzer connecté (" + m_arduino.getarduino_port_name() + ")";
    return true;
}

void AlerteSonore::jouer(NiveauAlerte a)
{
    char code = 'O';
    switch (a) {
    case NiveauAlerte::Nouveau:    code = 'N'; break;
    case NiveauAlerte::Valide:     code = 'V'; break;
    case NiveauAlerte::Normal:     code = 'O'; break;
    case NiveauAlerte::Surveiller: code = 'W'; break;
    case NiveauAlerte::Risque:     code = 'R'; break;
    }
    m_dernierEnvoi = QByteArray(1, code) + "\n";
    if (m_arduino.estConnecte())
        m_arduino.write_to_arduino(m_dernierEnvoi);
}

// Règle : un participant à risque l'emporte sur un participant à surveiller, qui l'emporte sur « tout va bien »
NiveauAlerte AlerteSonore::niveauDuBilan(const BilanEngagement &b)
{
    if (b.risque > 0)     return NiveauAlerte::Risque;
    if (b.surveiller > 0) return NiveauAlerte::Surveiller;
    return NiveauAlerte::Normal;
}

QString AlerteSonore::libelle(NiveauAlerte a)
{
    switch (a) {
    case NiveauAlerte::Nouveau:    return "Nouveau participant";
    case NiveauAlerte::Valide:     return "Participant validé";
    case NiveauAlerte::Normal:     return "Tout va bien";
    case NiveauAlerte::Surveiller: return "À surveiller";
    case NiveauAlerte::Risque:     return "Alarme : participants à risque";
    }
    return QString();
}

// envoie une lettre + '\n' à la carte (sonnerie des compétitions : D = début, F = fin, T = test)
void AlerteSonore::envoyer(char code)
{
    m_dernierEnvoi = QByteArray(1, code) + "\n";
    if (m_arduino.estConnecte())
        m_arduino.write_to_arduino(m_dernierEnvoi);
}
