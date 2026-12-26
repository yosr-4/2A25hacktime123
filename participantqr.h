#ifndef PARTICIPANTQR_H
#define PARTICIPANTQR_H

#include <QImage>
#include <QString>

// Générateur de QR code (écrit pour HackTime, aucune bibliothèque externe) : mode octets, correction d'erreur M,
// versions 1 à 20 (jusqu'à 660 octets). Retourne une image noir/blanc, ou une image nulle si le texte est trop long.
namespace Qr {
QImage image(const QString &texte, int tailleModule = 8, int zoneBlanche = 4);
int capaciteOctets();
}

#endif
