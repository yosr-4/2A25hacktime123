#include "sonneriecompetitions.h"

#include <QCheckBox>
#include <QDate>
#include <QDateTimeEdit>
#include <QLineEdit>
#include <QPainter>
#include <QPaintEvent>
#include <QSettings>
#include <QMessageBox>
#include <QVariantAnimation>
#include <QConicalGradient>
#include <QtMath>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QSqlError>
#include <QSqlQuery>
#include <QTableWidget>
#include <QTime>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#ifdef SONNERIE_COMPETITION_API
#include "competition.h"
#endif

SonnerieCompetitions::SonnerieCompetitions(AlerteSonore *buzzer, QObject *parent)
    : QObject(parent), m_buzzer(buzzer)
{
    m_timer = new QTimer(this);
    m_timer->setInterval(1000);
    connect(m_timer, &QTimer::timeout, this, [this]() { verifier(); emit tic(); });
    m_timer->start();
    chargerManuels();
}

// SELECT sur COMPETITION + PLANNING (même logique que Competition::lister() / Competition::planning())
int SonnerieCompetitions::chargerPlanning()
{
    m_db.clear();
    m_messageDb.clear();
#ifdef SONNERIE_COMPETITION_API
    // version HackTime : on réutilise le module de Yousser (Competition::lister + Competition::planning)
    const QVector<Competition> comps = Competition::lister();
    for (const Competition &comp : comps) {
        const QVector<EtapePlanning> etapes = Competition::planning(comp.getId());
        for (const EtapePlanning &e : etapes) {
            const QTime hd = QTime::fromString(e.heureDebut.left(5), "HH:mm");
            const QTime hf = QTime::fromString(e.heureFin.left(5), "HH:mm");
            if (!comp.getDateDebut().isValid() || !hd.isValid() || !hf.isValid() || e.jour < 1) continue;
            Creneau c;
            c.competition = comp.getNom();
            c.activite = e.activite;
            c.salle = e.salle;
            const QDate jourDate = comp.getDateDebut().addDays(e.jour - 1);
            c.debut = QDateTime(jourDate, hd);
            c.fin = QDateTime(jourDate, hf);
            if (c.fin <= c.debut) continue;
            m_db.append(c);
        }
    }
    m_messageDb = m_db.isEmpty() ? QString("Planning Oracle vide ou absent : utilisez les créneaux manuels ou le test")
                                 : QString("%1 créneau(x) lu(s) dans le module Compétitions").arg(m_db.size());
    emit planningChange();
    return m_db.size();
#endif
    QSqlQuery q;
    if (!q.exec("SELECT C.NOM, C.DATE_DEBUT, P.JOUR, P.HEURE_DEBUT, P.HEURE_FIN, P.ACTIVITE, P.SALLE "
                "FROM COMPETITION C JOIN PLANNING P ON P.ID_COMPETITION = C.ID_COMPETITION "
                "ORDER BY C.DATE_DEBUT, P.JOUR, P.HEURE_DEBUT")) {
        m_messageDb = "Planning Oracle absent : utilisez les créneaux manuels ou le test";
        emit planningChange();
        return 0;
    }
    while (q.next()) {
        const QDate d0 = q.value(1).toDate();
        const int jour = q.value(2).toInt();
        const QTime hd = QTime::fromString(q.value(3).toString().trimmed().left(5), "HH:mm");
        const QTime hf = QTime::fromString(q.value(4).toString().trimmed().left(5), "HH:mm");
        if (!d0.isValid() || !hd.isValid() || !hf.isValid() || jour < 1) continue;
        Creneau c;
        c.competition = q.value(0).toString().trimmed();
        c.activite = q.value(5).toString().trimmed();
        c.salle = q.value(6).toString().trimmed();
        const QDate jourDate = d0.addDays(jour - 1);
        c.debut = QDateTime(jourDate, hd);
        c.fin = QDateTime(jourDate, hf);
        if (c.fin <= c.debut) continue;
        m_db.append(c);
    }
    m_messageDb = QString("%1 créneau(x) lu(s) dans Oracle").arg(m_db.size());
    emit planningChange();
    return m_db.size();
}

void SonnerieCompetitions::ajouterCreneau(const Creneau &c)
{
    m_db.append(c);
    emit planningChange();
}

void SonnerieCompetitions::lancerTest(int secDebut, int secFin)
{
    m_test.clear();
    Creneau c;
    c.competition = "TEST";
    c.activite = "Simulation";
    c.salle = "-";
    c.debut = maintenant().addSecs(secDebut);
    c.fin = maintenant().addSecs(secFin);
    c.test = true;
    m_deja.remove(c.cle());
    m_test.append(c);
    emit planningChange();
}

void SonnerieCompetitions::arreterTest()
{
    m_test.clear();
    emit planningChange();
}

void SonnerieCompetitions::jouer(bool debut)
{
    if (m_buzzer) {
        m_buzzer->connecter();
        m_buzzer->envoyer(debut ? 'D' : 'F');
    }
}

QList<Creneau> SonnerieCompetitions::creneaux() const
{
    QList<Creneau> l = m_db + m_manuel + m_test;
    std::sort(l.begin(), l.end(), [](const Creneau &a, const Creneau &b) { return a.debut < b.debut; });
    return l;
}

void SonnerieCompetitions::verifier()
{
    if (!m_active) return;
    const QDateTime now = maintenant();
    for (const Creneau &c : creneaux()) {
        // on ne sonne que pour un événement qui vient d'arriver (pas pour le passé au démarrage)
        const QString kd = "D" + c.cle(), kf = "F" + c.cle();
        if (!m_deja.contains(kd) && now >= c.debut) {
            m_deja.insert(kd);
            if (c.debut.secsTo(now) <= 30) {
                jouer(true);
                ++m_nbSonneries;
                m_derniere = QString("%1  DÉBUT %2 (%3)").arg(now.toString("HH:mm:ss"), c.activite, c.competition);
                emit sonnerie(true, m_derniere);
            }
        }
        if (!m_deja.contains(kf) && now >= c.fin) {
            m_deja.insert(kf);
            if (c.fin.secsTo(now) <= 30) {
                jouer(false);
                ++m_nbSonneries;
                m_derniere = QString("%1  FIN %2 (%3)").arg(now.toString("HH:mm:ss"), c.activite, c.competition);
                emit sonnerie(false, m_derniere);
            }
        }
    }
}

EtatChrono SonnerieCompetitions::etat() const
{
    const QDateTime now = maintenant();
    EtatChrono e;
    const QList<Creneau> l = creneaux();
    for (const Creneau &c : l)                              // créneau en cours ?
        if (c.debut <= now && now < c.fin) {
            e.type = EtatChrono::EnCours; e.creneau = c;
            e.secondes = now.secsTo(c.fin); e.duree = c.debut.secsTo(c.fin);
            return e;
        }
    for (const Creneau &c : l)                              // sinon le prochain à venir
        if (c.debut > now) {
            e.type = EtatChrono::AvantDebut; e.creneau = c;
            e.secondes = now.secsTo(c.debut); e.duree = c.debut.secsTo(c.fin);
            return e;
        }
    return e;
}

QString SonnerieCompetitions::formater(qint64 s)
{
    if (s < 0) s = 0;
    return QString("%1:%2:%3").arg(s / 3600, 2, 10, QChar('0')).arg((s / 60) % 60, 2, 10, QChar('0')).arg(s % 60, 2, 10, QChar('0'));
}

QString SonnerieCompetitions::texteEtat(const EtatChrono &e)
{
    switch (e.type) {
    case EtatChrono::EnCours:
        return QString("En cours : %1 – %2  →  fin dans").arg(e.creneau.competition, e.creneau.activite);
    case EtatChrono::AvantDebut:
        return QString("Prochain : %1 – %2  →  début dans").arg(e.creneau.competition, e.creneau.activite);
    default:
        return "Aucun créneau à venir";
    }
}


// ---------- créneaux saisis à la main (gardés dans les réglages de l'utilisateur) ----------
void SonnerieCompetitions::ajouterManuel(const Creneau &c0)
{
    Creneau c = c0;
    c.manuel = true;
    m_manuel.append(c);
    sauverManuels();
    emit planningChange();
}

bool SonnerieCompetitions::supprimer(const Creneau &c)
{
    bool ok = false;
    for (int i = m_manuel.size() - 1; i >= 0; --i)
        if (m_manuel[i].cle() == c.cle()) { m_manuel.removeAt(i); ok = true; }
    for (int i = m_test.size() - 1; i >= 0; --i)
        if (m_test[i].cle() == c.cle()) { m_test.removeAt(i); ok = true; }
    if (ok) { sauverManuels(); emit planningChange(); }
    return ok;
}

void SonnerieCompetitions::sauverManuels() const
{
    QStringList l;
    for (const Creneau &c : m_manuel)
        l << c.competition + "\t" + c.activite + "\t" + c.salle + "\t" + c.debut.toString(Qt::ISODate) + "\t" + c.fin.toString(Qt::ISODate);
    QSettings("HackTime", "SonnerieCompetitions").setValue("manuels", l);
}

void SonnerieCompetitions::chargerManuels()
{
    const QStringList l = QSettings("HackTime", "SonnerieCompetitions").value("manuels").toStringList();
    for (const QString &s : l) {
        const QStringList p = s.split('\t');
        if (p.size() < 5) continue;
        Creneau c;
        c.competition = p[0]; c.activite = p[1]; c.salle = p[2];
        c.debut = QDateTime::fromString(p[3], Qt::ISODate);
        c.fin = QDateTime::fromString(p[4], Qt::ISODate);
        c.manuel = true;
        if (!c.debut.isValid() || !c.fin.isValid() || c.fin < QDateTime::currentDateTime().addDays(-1)) continue;
        m_manuel.append(c);
    }
}

// =====================================================================
//  ChronoWidget : dessin animé
// =====================================================================
ChronoWidget::ChronoWidget(QWidget *parent) : QWidget(parent)
{
    setMinimumSize(300, 300);
    m_horloge.start();
    m_vie.start();
    m_anim = new QTimer(this);
    m_anim->setInterval(33);
    connect(m_anim, &QTimer::timeout, this, [this]() {
        m_frac += (m_cible - m_frac) * 0.12;           // l'anneau glisse en douceur vers sa valeur
        if (m_flashActif && m_depuisFlash.elapsed() > 1600) m_flashActif = false;
        update();
    });
}

void ChronoWidget::showEvent(QShowEvent *) { m_anim->start(); }
void ChronoWidget::hideEvent(QHideEvent *) { m_anim->stop(); }

void ChronoWidget::setEtat(const EtatChrono &e)
{
    m_etat = e;
    if (e.secondes != m_derniereSec) { m_derniereSec = e.secondes; m_horloge.restart(); }
    if (e.type == EtatChrono::EnCours && e.duree > 0) m_cible = double(e.secondes) / e.duree;
    else if (e.type == EtatChrono::AvantDebut) m_cible = qMin(1.0, e.secondes / 3600.0);
    else m_cible = 0.0;
    update();
}

void ChronoWidget::flash(bool debut)
{
    m_flashDebut = debut;
    m_flashActif = true;
    m_depuisFlash.restart();
}

void ChronoWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QPointF c(width() / 2.0, height() / 2.0);
    const double r = qMin(width(), height()) / 2.0 - 26;
    const double t = m_vie.elapsed() / 1000.0;

    const bool actif = m_etat.type != EtatChrono::Aucun;
    const bool urgent = actif && m_etat.secondes <= 10;
    QColor col = !actif ? QColor("#94a3b8") : (m_etat.type == EtatChrono::EnCours ? QColor("#16a34a") : QColor("#2563eb"));
    if (urgent) col = (m_etat.secondes <= 5) ? QColor("#ef4444") : QColor("#f59e0b");

    // halo qui pulse (plus vite pendant les 10 dernières secondes)
    const double vitesse = urgent ? 2.6 : 0.8;
    const double pulse = (qSin(t * 2 * M_PI * vitesse) + 1) / 2;
    if (actif) {
        QColor h = col; h.setAlpha(int(40 + 50 * pulse));
        QRadialGradient g(c, r + 26);
        g.setColorAt(0.80, QColor(h.red(), h.green(), h.blue(), 0));
        g.setColorAt(0.92, h);
        g.setColorAt(1.0, QColor(h.red(), h.green(), h.blue(), 0));
        p.setPen(Qt::NoPen);
        p.setBrush(g);
        p.drawEllipse(c, r + 10 + 12 * pulse, r + 10 + 12 * pulse);
    }

    // disque central
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#ffffff"));
    p.drawEllipse(c, r - 12, r - 12);

    // graduations (60) : celle de la seconde courante s'allume
    for (int i = 0; i < 60; ++i) {
        p.save();
        p.translate(c);
        p.rotate(i * 6.0);
        const bool courante = actif && (i == int((m_etat.secondes % 60 + 60) % 60));
        p.setPen(QPen(courante ? col : QColor("#cbd5e1"), courante ? 3 : 1.5, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(0, -(r + 6)), QPointF(0, -(r + (courante ? 16 : 11))));
        p.restore();
    }

    // anneau de fond + anneau de progression
    const QRectF rect(c.x() - r + 6, c.y() - r + 6, 2 * r - 12, 2 * r - 12);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor("#e2e8f0"), 14, Qt::SolidLine, Qt::RoundCap));
    p.drawArc(rect, 0, 360 * 16);
    if (actif && m_frac > 0.002) {
        QColor lueur = col; lueur.setAlpha(70);
        p.setPen(QPen(lueur, 22, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(rect, 90 * 16, int(-m_frac * 360 * 16));
        p.setPen(QPen(col, 14, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(rect, 90 * 16, int(-m_frac * 360 * 16));
        // point lumineux au bout de l'arc
        const double ang = qDegreesToRadians(90.0 - m_frac * 360.0);
        const QPointF tete(c.x() + (rect.width() / 2) * qCos(ang), c.y() - (rect.width() / 2) * qSin(ang));
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::white);
        p.drawEllipse(tete, 4.5 + 1.5 * pulse, 4.5 + 1.5 * pulse);
    }

    // textes
    QString haut = !actif ? "AUCUN CRÉNEAU"
                 : (m_etat.type == EtatChrono::EnCours ? "FIN DANS" : "DÉBUT DANS");
    p.setPen(QColor("#64748b"));
    QFont f1("Segoe UI"); f1.setPixelSize(13); f1.setBold(true); f1.setLetterSpacing(QFont::AbsoluteSpacing, 2);
    p.setFont(f1);
    p.drawText(QRectF(c.x() - r, c.y() - r * 0.52, 2 * r, 22), Qt::AlignCenter, haut);

    // chiffres : petit « rebond » à chaque seconde
    const double ph = qMin(1.0, m_horloge.elapsed() / 350.0);
    const double echelle = 1.0 + 0.07 * (1.0 - ph) * (1.0 - ph);
    p.save();
    p.translate(c.x(), c.y() + 2);
    p.scale(echelle, echelle);
    QFont f2("Consolas"); f2.setStyleHint(QFont::Monospace); f2.setPixelSize(int(r * 0.30)); f2.setBold(true);
    p.setFont(f2);
    p.setPen(actif ? col.darker(115) : QColor("#94a3b8"));
    p.drawText(QRectF(-r, -30, 2 * r, 60), Qt::AlignCenter, actif ? SonnerieCompetitions::formater(m_etat.secondes) : "--:--:--");
    p.restore();

    QFont f3("Segoe UI"); f3.setPixelSize(13);
    p.setFont(f3);
    p.setPen(QColor("#334155"));
    QString bas = actif ? (m_etat.creneau.competition + "\n" + m_etat.creneau.activite) : QString("Ajoutez un créneau ou lancez le test");
    p.drawText(QRectF(c.x() - r * 0.8, c.y() + r * 0.26, r * 1.6, 44), Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, bas);

    // ondes au moment de la sonnerie
    if (m_flashActif) {
        const double k = m_depuisFlash.elapsed() / 1600.0;
        const QColor oc = m_flashDebut ? QColor("#16a34a") : QColor("#f97316");
        for (int i = 0; i < 3; ++i) {
            const double kk = k - i * 0.14;
            if (kk <= 0 || kk >= 1) continue;
            QColor w = oc; w.setAlpha(int(200 * (1 - kk)));
            p.setPen(QPen(w, 5 * (1 - kk) + 1));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(c, r * (0.55 + 0.6 * kk), r * (0.55 + 0.6 * kk));
        }
        // « cloche » qui s'affiche et s'agite
        QFont fe("Segoe UI Emoji"); fe.setPixelSize(34);
        p.setFont(fe);
        p.save();
        p.translate(c.x(), c.y() - r * 0.80);
        p.rotate(18 * qSin(k * 40) * (1 - k));
        p.setPen(oc);
        p.drawText(QRectF(-30, -22, 60, 44), Qt::AlignCenter, m_flashDebut ? "🔔" : "🔕");
        p.restore();
    }
}

// =====================================================================
FenetreSonnerie::FenetreSonnerie(SonnerieCompetitions *s, QWidget *parent)
    : QDialog(parent), m_s(s)
{
    setWindowTitle("Sonnerie des compétitions (Arduino)");
    setMinimumSize(700, 760);
    setStyleSheet("QDialog { background: #f8fafc; } QLabel { color: #0f172a; }"
                  "QPushButton { background: #2563eb; color: white; border: none; border-radius: 8px; padding: 9px 14px; font-weight: bold; }"
                  "QPushButton:hover { background: #1d4ed8; }"
                  "QPushButton#sec { background: #ffffff; color: #334155; border: 1px solid #cbd5e1; }"
                  "QPushButton#sec:hover { background: #f1f5f9; }"
                  "QPushButton#danger { background: #ffffff; color: #b91c1c; border: 1px solid #fecaca; }"
                  "QPushButton#danger:hover { background: #fef2f2; }"
                  "QLineEdit, QDateTimeEdit { background: white; color: #0f172a; border: 1px solid #cbd5e1; border-radius: 6px; padding: 6px; }"
                  "QTableWidget { background: white; border: 1px solid #e2e8f0; border-radius: 8px; color: #0f172a; }"
                  "QTableWidget::item:selected { background: #dbeafe; color: #0f172a; }"
                  "QHeaderView::section { background: #f1f5f9; color: #334155; border: none; padding: 5px; font-weight: bold; }");
    QVBoxLayout *v = new QVBoxLayout(this);
    v->setSpacing(8);

    QLabel *t = new QLabel("🔔  Sonnerie des compétitions", this);
    t->setStyleSheet("font-size: 18px; font-weight: bold;");
    m_etatBuzzer = new QLabel(this);
    m_etatBuzzer->setWordWrap(true);
    QLabel *regle = new QLabel("Début d'un créneau : <b>1 bip long et aigu</b> &nbsp;•&nbsp; Fin du créneau : <b>2 bips courts et graves</b>", this);
    regle->setStyleSheet("font-size: 12px; color: #475569;");

    m_chrono = new ChronoWidget(this);

    // ----- choix manuel de l'heure de début et de fin -----
    QLabel *tForm = new QLabel("➕  Choisir moi-même l'heure de la compétition", this);
    tForm->setStyleSheet("font-size: 13px; font-weight: bold; color: #0f172a;");
    m_nom = new QLineEdit(this);
    m_nom->setPlaceholderText("Nom (ex : Hackathon – Coding)");
    QDateTime d0 = QDateTime::currentDateTime().addSecs(120);
    d0 = QDateTime(d0.date(), QTime(d0.time().hour(), d0.time().minute(), 0));
    m_dDebut = new QDateTimeEdit(d0, this);
    m_dFin = new QDateTimeEdit(d0.addSecs(90 * 60), this);
    for (QDateTimeEdit *e : {m_dDebut, m_dFin}) {
        e->setDisplayFormat("dd/MM/yyyy HH:mm:ss");
        e->setCalendarPopup(true);
    }
    QPushButton *bAdd = new QPushButton("Ajouter", this);
    QHBoxLayout *hf = new QHBoxLayout;
    hf->addWidget(m_nom, 2);
    hf->addWidget(new QLabel("Début", this)); hf->addWidget(m_dDebut, 2);
    hf->addWidget(new QLabel("Fin", this)); hf->addWidget(m_dFin, 2);
    hf->addWidget(bAdd);
    connect(bAdd, &QPushButton::clicked, this, [this]() { ajouterManuel(); });

    m_table = new QTableWidget(this);
    m_table->setColumnCount(5);
    m_table->setHorizontalHeaderLabels({"Compétition", "Source", "Salle", "Début", "Fin"});
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->verticalHeader()->setVisible(false);
    m_table->setMinimumHeight(110);

    m_journal = new QLabel("Dernière sonnerie : aucune", this);
    m_journal->setStyleSheet("font-size: 12px; font-weight: bold; color: #334155;");
    m_chkAuto = new QCheckBox("Sonnerie automatique", this);
    m_chkAuto->setChecked(m_s->active());
    m_chkAuto->setStyleSheet("color: #334155;");
    connect(m_chkAuto, &QCheckBox::toggled, this, [this](bool b) { m_s->setActive(b); });

    QPushButton *bTest = new QPushButton("▶  Test : début dans 5 s, fin dans 10 s", this);
    QPushButton *bD = new QPushButton("🔊 Son début", this);
    QPushButton *bF = new QPushButton("🔊 Son fin", this);
    QPushButton *bRel = new QPushButton("↻ Recharger Oracle", this);
    QPushButton *bCo = new QPushButton("🔌 Reconnecter", this);
    QPushButton *bDel = new QPushButton("🗑 Supprimer le créneau choisi", this);
    for (QPushButton *b : {bD, bF, bRel, bCo}) b->setObjectName("sec");
    bDel->setObjectName("danger");
    connect(bTest, &QPushButton::clicked, this, [this]() { m_s->lancerTest(5, 10); rafraichir(); });
    connect(bD, &QPushButton::clicked, this, [this]() { m_s->jouer(true); m_chrono->flash(true); });
    connect(bF, &QPushButton::clicked, this, [this]() { m_s->jouer(false); m_chrono->flash(false); });
    connect(bRel, &QPushButton::clicked, this, [this]() { m_s->chargerPlanning(); rafraichir(); });
    connect(bCo, &QPushButton::clicked, this, [this]() { m_s->buzzer()->connecter(); rafraichir(); });
    connect(bDel, &QPushButton::clicked, this, [this]() { supprimerSelection(); });

    QHBoxLayout *h2 = new QHBoxLayout; h2->addWidget(bD); h2->addWidget(bF); h2->addWidget(bRel); h2->addWidget(bCo);
    QHBoxLayout *hc = new QHBoxLayout; hc->addStretch(); hc->addWidget(m_chrono); hc->addStretch();

    v->addWidget(t); v->addWidget(m_etatBuzzer); v->addWidget(regle);
    v->addLayout(hc, 1);
    v->addWidget(tForm); v->addLayout(hf);
    v->addWidget(m_table); v->addWidget(bDel);
    v->addWidget(m_journal); v->addWidget(m_chkAuto);
    v->addWidget(bTest); v->addLayout(h2);

    connect(m_s, &SonnerieCompetitions::tic, this, &FenetreSonnerie::rafraichir);
    connect(m_s, &SonnerieCompetitions::planningChange, this, &FenetreSonnerie::remplirTable);
    connect(m_s, &SonnerieCompetitions::sonnerie, this, [this](bool d, const QString &txt) {
        m_journal->setText((d ? "🔔 " : "🔕 ") + txt);
        m_chrono->flash(d);
    });
    remplirTable();
    rafraichir();
}

void FenetreSonnerie::ajouterManuel()
{
    if (m_dFin->dateTime() <= m_dDebut->dateTime()) {
        m_journal->setText("⚠ La fin doit être après le début.");
        return;
    }
    Creneau c;
    c.competition = m_nom->text().trimmed().isEmpty() ? QString("Compétition") : m_nom->text().trimmed();
    c.activite = "Manuel";
    c.salle = "-";
    c.debut = m_dDebut->dateTime();
    c.fin = m_dFin->dateTime();
    m_s->ajouterManuel(c);
    m_journal->setText("✔ Créneau ajouté : " + c.debut.toString("dd/MM HH:mm:ss") + " → " + c.fin.toString("HH:mm:ss"));
}

void FenetreSonnerie::supprimerSelection()
{
    const int r = m_table->currentRow();
    if (r < 0 || r >= m_lignes.size()) { m_journal->setText("Choisissez d'abord une ligne."); return; }
    if (!m_s->supprimer(m_lignes[r]))
        m_journal->setText("Ce créneau vient d'Oracle : modifiez-le dans le module Compétitions.");
}

void FenetreSonnerie::remplirTable()
{
    m_lignes = m_s->creneaux();
    m_table->setRowCount(m_lignes.size());
    for (int i = 0; i < m_lignes.size(); ++i) {
        const Creneau &c = m_lignes[i];
        const QString src = c.test ? "Test" : (c.manuel ? "Manuel" : "Oracle");
        const QStringList cols = {c.competition + (c.activite.isEmpty() || c.manuel || c.test ? "" : " – " + c.activite), src, c.salle,
                                  c.debut.toString("dd/MM HH:mm:ss"), c.fin.toString("dd/MM HH:mm:ss")};
        for (int j = 0; j < 5; ++j) m_table->setItem(i, j, new QTableWidgetItem(cols[j]));
    }
}

void FenetreSonnerie::rafraichir()
{
    const bool ok = m_s->buzzer() && m_s->buzzer()->estConnecte();
    m_etatBuzzer->setText((ok ? "● " : "○ ") + (m_s->buzzer() ? m_s->buzzer()->etat() : QString("Buzzer absent"))
                          + (m_s->messageDb().isEmpty() ? "" : "   |   " + m_s->messageDb()));
    m_etatBuzzer->setStyleSheet(QString("font-size: 11px; color: %1;").arg(ok ? "#15803d" : "#94a3b8"));
    m_chrono->setEtat(m_s->etat());
}
