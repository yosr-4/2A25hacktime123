#ifndef PARTICIPANTFX_H
#define PARTICIPANTFX_H

#include <QWidget>
#include <QColor>
#include <QString>
#include <functional>

class QDialog;
class QLabel;

// Effets visuels communs du module Participants (même thème bleu nuit / orange que le reste de HackTime)
namespace Fx {

// Au survol de la souris, le widget « se soulève » : ombre douce qui grandit (animation fluide)
void soulever(QWidget *w, const QColor &couleur = QColor(13, 27, 42), int flouRepos = 6, int flouSurvol = 26, int decalage = 6);

// Rend un widget cliquable (curseur main + action au clic)
void cliquable(QWidget *w, std::function<void()> action, const QString &infobulle = QString());

// Apparition en fondu de la fenêtre à l'ouverture
void fondu(QDialog *d, int dureeMs = 260);

// Compteur animé : le nombre grimpe de 0 à la valeur (suffixe : « / 100 », « % »...)
void compter(QLabel *l, double cible, const QString &suffixe = QString(), int dureeMs = 850);

// Une couleur par compétence (codes : DEV, DESIGN, DATA...) ; accepte aussi le libellé affiché
QColor couleurCompetence(const QString &codeOuLibelle);

// Indicateur « places de l'équipe » : 6 sièges, remplis = membres, repère à 4 (minimum requis)
class Sieges : public QWidget {
public:
    Sieges(int occupes, int total, int minimum, const QColor &couleur, QWidget *parent = nullptr);
    QSize sizeHint() const override { return QSize(m_total * 22 + 4, 22); }
protected:
    void paintEvent(QPaintEvent *) override;
    void showEvent(QShowEvent *) override;
private:
    int m_occupes, m_total, m_min;
    QColor m_couleur;
    double m_progres = 0.0;
};

} // namespace Fx

#endif
