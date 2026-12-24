#include "participantfx.h"

#include <QGraphicsDropShadowEffect>
#include <QVariantAnimation>
#include <QPropertyAnimation>
#include <QEasingCurve>
#include <QEvent>
#include <QDialog>
#include <QLabel>
#include <QPainter>
#include <QPointer>
#include <cmath>
#include <QShowEvent>
#include <QMouseEvent>
#include <QTimer>

namespace {

class SouleveFiltre : public QObject {
public:
    SouleveFiltre(QWidget *cible, QGraphicsDropShadowEffect *fx, const QColor &c, int flou0, int flou1, int dy)
        : QObject(cible), m_fx(fx), m_c(c), m_f0(flou0), m_f1(flou1), m_dy(dy)
    {
        m_anim = new QVariantAnimation(this);
        m_anim->setDuration(190);
        m_anim->setEasingCurve(QEasingCurve::OutCubic);
        QObject::connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { appliquer(v.toDouble()); });
        appliquer(0.0);
    }

    bool eventFilter(QObject *o, QEvent *e) override {
        if (e->type() == QEvent::Enter) aller(1.0);
        else if (e->type() == QEvent::Leave) aller(0.0);
        return QObject::eventFilter(o, e);
    }

private:
    void aller(double vers) {
        m_anim->stop();
        m_anim->setStartValue(m_val);
        m_anim->setEndValue(vers);
        m_anim->start();
    }
    void appliquer(double t) {
        m_val = t;
        if (!m_fx) return;
        m_fx->setBlurRadius(m_f0 + (m_f1 - m_f0) * t);
        m_fx->setOffset(0, 1 + (m_dy - 1) * t);
        QColor c = m_c;
        c.setAlpha(int(34 + 70 * t));
        m_fx->setColor(c);
    }

    QPointer<QGraphicsDropShadowEffect> m_fx;
    QVariantAnimation *m_anim = nullptr;
    QColor m_c;
    int m_f0, m_f1, m_dy;
    double m_val = 0.0;
};

class FonduFiltre : public QObject {
public:
    FonduFiltre(QDialog *d, int ms) : QObject(d), m_ms(ms) {}
    bool eventFilter(QObject *o, QEvent *e) override {
        if (e->type() == QEvent::Show) {
            if (QWidget *w = qobject_cast<QWidget *>(o)) {
                w->setWindowOpacity(0.0);
                QPropertyAnimation *a = new QPropertyAnimation(w, "windowOpacity", w);
                a->setDuration(m_ms);
                a->setStartValue(0.0);
                a->setEndValue(1.0);
                a->setEasingCurve(QEasingCurve::OutCubic);
                a->start(QAbstractAnimation::DeleteWhenStopped);
            }
        }
        return QObject::eventFilter(o, e);
    }
private:
    int m_ms;
};

class ClicFiltre : public QObject {
public:
    ClicFiltre(QWidget *w, std::function<void()> a) : QObject(w), m_a(std::move(a)) {}
    bool eventFilter(QObject *o, QEvent *e) override {
        if (e->type() == QEvent::MouseButtonRelease) {
            QWidget *w = qobject_cast<QWidget *>(o);
            QMouseEvent *me = static_cast<QMouseEvent *>(e);
            if (w && me->button() == Qt::LeftButton && w->rect().contains(me->position().toPoint())) {
                QTimer::singleShot(0, this, m_a);
                return true;
            }
        }
        return QObject::eventFilter(o, e);
    }
private:
    std::function<void()> m_a;
};

} // namespace

namespace Fx {

void cliquable(QWidget *w, std::function<void()> action, const QString &infobulle)
{
    if (!w) return;
    w->setCursor(Qt::PointingHandCursor);
    if (!infobulle.isEmpty()) w->setToolTip(infobulle);
    w->installEventFilter(new ClicFiltre(w, std::move(action)));
    // les enfants (étiquettes) laissent passer le clic jusqu'à la carte
    for (QWidget *f : w->findChildren<QWidget *>()) f->setAttribute(Qt::WA_TransparentForMouseEvents);
}

void soulever(QWidget *w, const QColor &couleur, int flouRepos, int flouSurvol, int decalage)
{
    if (!w) return;
    QGraphicsDropShadowEffect *fx = new QGraphicsDropShadowEffect(w);
    w->setGraphicsEffect(fx);
    SouleveFiltre *f = new SouleveFiltre(w, fx, couleur, flouRepos, flouSurvol, decalage);
    w->installEventFilter(f);
}

void fondu(QDialog *d, int dureeMs)
{
    if (!d) return;
    d->installEventFilter(new FonduFiltre(d, dureeMs));
}

void compter(QLabel *l, double cible, const QString &suffixe, int dureeMs)
{
    if (!l) return;
    const bool entier = std::fabs(cible - std::round(cible)) < 1e-9;
    QVariantAnimation *a = new QVariantAnimation(l);
    a->setDuration(dureeMs);
    a->setStartValue(0.0);
    a->setEndValue(cible);
    a->setEasingCurve(QEasingCurve::OutCubic);
    QObject::connect(a, &QVariantAnimation::valueChanged, l, [l, entier, suffixe](const QVariant &v) {
        l->setText((entier ? QString::number(qRound(v.toDouble())) : QString::number(v.toDouble(), 'f', 1)) + suffixe);
    });
    a->start(QAbstractAnimation::DeleteWhenStopped);
}

QColor couleurCompetence(const QString &c)
{
    const QString k = c.trimmed().toUpper();
    if (k == "DEV" || k.startsWith("DÉVELOPPEMENT") || k.startsWith("DEVELOPPEMENT")) return QColor("#2563eb");
    if (k == "DESIGN") return QColor("#db2777");
    if (k == "DATA" || k.startsWith("DATA")) return QColor("#7c3aed");
    if (k == "MARKETING") return QColor("#ea580c");
    if (k == "GESTION" || k.startsWith("GESTION")) return QColor("#0891b2");
    if (k == "MOBILE") return QColor("#0d9488");
    if (k == "CYBER" || k.startsWith("CYBER")) return QColor("#dc2626");
    if (k == "CLOUD" || k.startsWith("CLOUD")) return QColor("#0284c7");
    if (k == "IOT" || k.startsWith("IOT")) return QColor("#65a30d");
    if (k == "BLOCKCHAIN") return QColor("#ca8a04");
    if (k == "JEUX" || k.startsWith("JEUX")) return QColor("#9333ea");
    return QColor("#64748b");
}

Sieges::Sieges(int occupes, int total, int minimum, const QColor &couleur, QWidget *parent)
    : QWidget(parent), m_occupes(occupes), m_total(total), m_min(minimum), m_couleur(couleur)
{
    setFixedHeight(22);
    setMinimumWidth(m_total * 22 + 4);
}

void Sieges::showEvent(QShowEvent *)
{
    QVariantAnimation *a = new QVariantAnimation(this);
    a->setDuration(650);
    a->setStartValue(0.0);
    a->setEndValue(1.0);
    a->setEasingCurve(QEasingCurve::OutCubic);
    QObject::connect(a, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { m_progres = v.toDouble(); update(); });
    a->start(QAbstractAnimation::DeleteWhenStopped);
}

void Sieges::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    for (int i = 0; i < m_total; ++i) {
        const QRectF r(2 + i * 22, 3, 16, 16);
        // chaque siège apparaît l'un après l'autre
        const double t = std::min(1.0, std::max(0.0, m_progres * (m_total + 1) - i));
        const bool plein = i < m_occupes;
        if (plein) {
            const double s = 0.4 + 0.6 * t;
            const QPointF c = r.center();
            const QRectF rr(c.x() - 8 * s, c.y() - 8 * s, 16 * s, 16 * s);
            p.setPen(Qt::NoPen);
            p.setBrush(m_couleur);
            p.drawRoundedRect(rr, 5 * s, 5 * s);
        } else {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(i < m_min ? QColor("#fb923c") : QColor("#cbd5e1"), 1.6, i < m_min ? Qt::DashLine : Qt::SolidLine));
            p.drawRoundedRect(r, 5, 5);
        }
    }
}

} // namespace Fx
