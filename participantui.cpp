// ============================================================================
//  participantui.cpp : interface du module Gestion des Participants (HackTime)
//  contrôle de saisie, composition d'équipes, engagement, statistiques, exports, certificat
//  (composition d'équipes, engagement, statistiques, exports PDF / Excel)
// ============================================================================
#include "participantui.h"
#include "participant.h"
#include "participantmail.h"
#include "participantalerte.h"
#include "sonneriecompetitions.h"
#include "participantfx.h"
#include "participantqr.h"
#include "ui_hacktime.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QCheckBox>
#include <QTableWidget>
#include <QHeaderView>
#include <QFrame>
#include <QPixmap>
#include <QPainter>
#include <QMessageBox>
#include <QDialog>
#include <QLineEdit>
#include <QEvent>
#include <QUrl>
#include <QApplication>
#include <QWidget>
#include <QFileDialog>
#include <QStandardPaths>
#include <QFile>
#include <QTextDocument>
#include <QPdfWriter>
#include <QPageSize>
#include <QBuffer>
#include <QSqlQuery>
#include <QSqlError>
#include <QSqlDatabase>
#include <QGraphicsOpacityEffect>
#include <QPropertyAnimation>
#include <QEasingCurve>
#include <QRegularExpression>
#include <QComboBox>
#include <QInputDialog>
#include <QDesktopServices>
#include <QSpinBox>
#include <QTabWidget>
#include <QScrollArea>
#include <QHash>
#include <QListWidget>
#include <QImage>
#include <QTextEdit>
#include <QClipboard>
#include <QToolButton>
#include <QTimer>
#include <QContextMenuEvent>
#include <QMenu>
#include <QDragEnterEvent>
#include <QMimeData>
#include <QDrag>
#include <QLinearGradient>
#include <QShowEvent>
#include <QMouseEvent>
#include <QToolTip>
#include <QVariantAnimation>
#include <QStandardItemModel>
#include <QMap>
#include <QSet>
#include <QList>
#include <QDate>
#include <QColor>
#include <QPolygonF>
#include <QPainterPath>
#include <QMarginsF>
#include <QByteArray>
#include <QVector>
#include <QDebug>
#include <QEvent>
#include <algorithm>
#include <functional>
#include <memory>
#include <cmath>

static QPixmap createHackTimeLogoPixmap();

namespace {

// ============================================================================
//  Graphique dessiné par le code (aucune dépendance QtCharts)
// ============================================================================
// Graphique animé dessiné par le code (aucune dépendance QtCharts).
// Modes : barres, courbe, anneau. Les formes « poussent » à l'ouverture de l'onglet,
// et la souris met en valeur l'élément survolé (avec son chiffre exact en infobulle).
class ChartWidget : public QWidget {
public:
    enum Mode { Barres, Courbe, Anneau };

    struct Point { QString etiquette; double valeur; QColor couleur; };

    explicit ChartWidget(QWidget *parent = nullptr) : QWidget(parent) {
        setMinimumSize(380, 230);
        setMouseTracking(true);
        m_anim = new QVariantAnimation(this);
        m_anim->setDuration(900);
        m_anim->setStartValue(0.0);
        m_anim->setEndValue(1.0);
        m_anim->setEasingCurve(QEasingCurve::OutCubic);
        QObject::connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { m_prog = v.toDouble(); update(); });
        m_survol = new QVariantAnimation(this);
        m_survol->setDuration(160);
        QObject::connect(m_survol, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { m_lueur = v.toDouble(); update(); });
    }

    void setDonnees(const QList<Point> &donnees, Mode mode, const QString &titre = QString()) {
        m_donnees = donnees;
        m_mode = mode;
        m_titre = titre;
        rejouer();
    }

    void rejouer() {
        m_anim->stop();
        m_prog = 0.0;
        m_anim->start();
        update();
    }

protected:
    void showEvent(QShowEvent *) override { rejouer(); }

    void leaveEvent(QEvent *) override { changerSurvol(-1); }

    void mouseMoveEvent(QMouseEvent *e) override {
        int idx = -1;
        if (m_mode == Anneau) {
            const QPointF c = m_centre;
            const double dx = e->position().x() - c.x(), dy = e->position().y() - c.y();
            const double r = std::sqrt(dx * dx + dy * dy);
            if (r >= m_rayon * 0.55 && r <= m_rayon + 8) {
                double ang = std::atan2(-dy, dx) * 180.0 / M_PI;      // 0° = droite, sens antihoraire
                ang = std::fmod(90.0 - ang + 720.0, 360.0);            // 0° = haut, sens horaire
                double tot = 0; for (const Point &d : m_donnees) tot += d.valeur;
                double cumul = 0;
                for (int i = 0; i < m_donnees.size() && tot > 0; ++i) {
                    cumul += 360.0 * m_donnees[i].valeur / tot;
                    if (ang <= cumul) { idx = i; break; }
                }
            }
        } else {
            for (int i = 0; i < m_zones.size(); ++i)
                if (m_zones[i].contains(e->position())) { idx = i; break; }
        }
        changerSurvol(idx);
        if (idx >= 0) {
            QToolTip::showText(e->globalPosition().toPoint(),
                               QString("<b>%1</b> : %2").arg(m_donnees[idx].etiquette).arg(formater(m_donnees[idx].valeur)), this);
        } else {
            QToolTip::hideText();
        }
    }

    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QPainterPath fond;
        fond.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 12, 12);
        p.fillPath(fond, QColor("#ffffff"));
        p.setPen(QPen(QColor("#e2e8f0"), 1));
        p.drawPath(fond);

        int top = 14;
        if (!m_titre.isEmpty()) {
            p.setPen(QColor("#0f172a"));
            QFont f("Arial", 10, QFont::Bold);
            p.setFont(f);
            p.drawText(QRect(16, 10, width() - 32, 22), Qt::AlignLeft | Qt::AlignVCenter, m_titre);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#f26b0f"));
            p.drawRoundedRect(QRectF(16, 33, 36, 3), 1.5, 1.5);
            top = 46;
        }

        m_zones.clear();
        if (m_donnees.isEmpty()) {
            p.setPen(QColor("#64748b"));
            p.setFont(QFont("Arial", 10));
            p.drawText(rect(), Qt::AlignCenter, "Aucune donnée à afficher");
            return;
        }
        if (m_mode == Anneau) { dessinerAnneau(p, top); return; }

        const int gauche = 46, droite = 18, bas = 38;
        const QRectF zone(gauche, top, width() - gauche - droite, height() - top - bas);

        double maxVal = 0;
        for (const Point &d : m_donnees) maxVal = std::max(maxVal, d.valeur);
        const double maxAxe = niceMax(maxVal);

        const int graduations = 4;
        p.setFont(QFont("Arial", 8));
        for (int i = 0; i <= graduations; ++i) {
            const double y = zone.bottom() - zone.height() * i / graduations;
            p.setPen(QPen(QColor("#e2e8f0"), 1, i == 0 ? Qt::SolidLine : Qt::DashLine));
            p.drawLine(QPointF(zone.left(), y), QPointF(zone.right(), y));
            p.setPen(QColor("#475569"));
            const double v = maxAxe * i / graduations;
            p.drawText(QRectF(2, y - 8, gauche - 8, 16), Qt::AlignRight | Qt::AlignVCenter, formater(v));
        }

        const int n = m_donnees.size();
        const double pas = zone.width() / n;

        if (m_mode == Barres) {
            const double largeur = std::min(64.0, pas * 0.62);
            for (int i = 0; i < n; ++i) {
                const Point &d = m_donnees[i];
                // chaque barre démarre un peu après la précédente (effet de vague)
                const double t = std::clamp(m_prog * (1.0 + 0.5 * n / std::max(1, n)) * 1.0 - 0.06 * i, 0.0, 1.0);
                const double te = 1.0 - std::pow(1.0 - t, 3);
                const double h = ((maxAxe > 0) ? zone.height() * d.valeur / maxAxe : 0) * te;
                const bool actif = (i == m_actif);
                const double gonfle = actif ? 5.0 * m_lueur : 0.0;
                const QRectF barre(zone.left() + pas * i + (pas - largeur) / 2 - gonfle / 2, zone.bottom() - h - gonfle, largeur + gonfle, h + gonfle);
                m_zones.append(QRectF(zone.left() + pas * i, zone.top(), pas, zone.height() + bas));
                QLinearGradient g(barre.topLeft(), barre.bottomLeft());
                QColor haut = d.couleur.lighter(actif ? 135 : 112);
                g.setColorAt(0, haut);
                g.setColorAt(1, d.couleur.darker(actif ? 100 : 108));
                p.setPen(Qt::NoPen);
                p.setBrush(g);
                p.drawRoundedRect(barre, 5, 5);

                p.setPen(QColor("#0f172a"));
                p.setFont(QFont("Arial", 9, QFont::Bold));
                p.setOpacity(std::min(1.0, te * 1.4));
                p.drawText(QRectF(barre.left() - 14, barre.top() - 19, barre.width() + 28, 16), Qt::AlignCenter, formater(d.valeur * te));
                p.setOpacity(1.0);

                p.setPen(actif ? QColor("#0d1b2a") : QColor("#334155"));
                p.setFont(QFont("Arial", 8, QFont::Bold));
                p.drawText(QRectF(zone.left() + pas * i, zone.bottom() + 4, pas, bas - 6),
                           Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, d.etiquette);
            }
        } else {
            QPolygonF poly;
            for (int i = 0; i < n; ++i) {
                const double x = zone.left() + pas * i + pas / 2;
                const double y = zone.bottom() - ((maxAxe > 0) ? zone.height() * m_donnees[i].valeur / maxAxe : 0) * m_prog;
                poly << QPointF(x, y);
                m_zones.append(QRectF(zone.left() + pas * i, zone.top(), pas, zone.height() + bas));
            }
            // aire douce sous la courbe
            QPolygonF aire = poly;
            aire << QPointF(poly.last().x(), zone.bottom()) << QPointF(poly.first().x(), zone.bottom());
            QLinearGradient g(0, zone.top(), 0, zone.bottom());
            g.setColorAt(0, QColor(37, 99, 235, 70));
            g.setColorAt(1, QColor(37, 99, 235, 5));
            p.setPen(Qt::NoPen);
            p.setBrush(g);
            p.drawPolygon(aire);
            p.setPen(QPen(QColor("#2563eb"), 2.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.setBrush(Qt::NoBrush);
            p.drawPolyline(poly);
            for (int i = 0; i < n; ++i) {
                const bool actif = (i == m_actif);
                const double r = 4 + (actif ? 3 * m_lueur : 0);
                p.setPen(QPen(QColor("#ffffff"), 2));
                p.setBrush(QColor("#ea580c"));
                p.drawEllipse(poly[i], r, r);
                p.setPen(QColor("#0f172a"));
                p.setFont(QFont("Arial", 8, QFont::Bold));
                p.drawText(QRectF(poly[i].x() - 16, poly[i].y() - 22, 32, 14), Qt::AlignCenter, formater(m_donnees[i].valeur));
                p.setPen(QColor("#334155"));
                p.setFont(QFont("Arial", 8));
                p.drawText(QRectF(zone.left() + pas * i, zone.bottom() + 4, pas, bas - 6),
                           Qt::AlignHCenter | Qt::AlignTop, m_donnees[i].etiquette);
            }
        }
    }

private:
    void dessinerAnneau(QPainter &p, int top) {
        double total = 0;
        for (const Point &d : m_donnees) total += d.valeur;
        const QRectF zone(14, top, width() * 0.52 - 14, height() - top - 14);
        const double diam = std::min(zone.width(), zone.height()) - 16;
        m_rayon = diam / 2;
        m_centre = QPointF(zone.center().x(), zone.center().y());
        if (total <= 0) { p.setPen(QColor("#64748b")); p.drawText(rect(), Qt::AlignCenter, "Aucune donnée"); return; }

        double angle = 90.0;       // départ en haut, sens horaire
        for (int i = 0; i < m_donnees.size(); ++i) {
            const double part = 360.0 * m_donnees[i].valeur / total * m_prog;
            const bool actif = (i == m_actif);
            const double gonfle = actif ? 7.0 * m_lueur : 0.0;
            const QRectF r(m_centre.x() - m_rayon - gonfle, m_centre.y() - m_rayon - gonfle, 2 * (m_rayon + gonfle), 2 * (m_rayon + gonfle));
            p.setPen(QPen(QColor("#ffffff"), 2));
            p.setBrush(m_donnees[i].couleur);
            p.drawPie(r, int(angle * 16), int(-part * 16));
            angle -= part;
        }
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#ffffff"));
        p.drawEllipse(m_centre, m_rayon * 0.58, m_rayon * 0.58);
        p.setPen(QColor("#0d1b2a"));
        p.setFont(QFont("Arial", 20, QFont::Bold));
        p.drawText(QRectF(m_centre.x() - m_rayon * 0.5, m_centre.y() - 22, m_rayon, 28), Qt::AlignCenter,
                   QString::number(qRound(total * m_prog)));
        p.setPen(QColor("#64748b"));
        p.setFont(QFont("Arial", 8));
        p.drawText(QRectF(m_centre.x() - m_rayon * 0.5, m_centre.y() + 5, m_rayon, 16), Qt::AlignCenter, "au total");

        // légende à droite
        const double lx = width() * 0.56;
        double ly = top + 6;
        const double pasL = std::min(26.0, double(height() - top - 20) / std::max<int>(1, m_donnees.size()));
        for (int i = 0; i < m_donnees.size(); ++i) {
            const bool actif = (i == m_actif);
            p.setPen(Qt::NoPen);
            p.setBrush(m_donnees[i].couleur);
            p.drawRoundedRect(QRectF(lx, ly + 3, 12, 12), 3, 3);
            p.setPen(actif ? QColor("#0d1b2a") : QColor("#334155"));
            p.setFont(QFont("Arial", 9, actif ? QFont::Bold : QFont::Normal));
            p.drawText(QRectF(lx + 20, ly, width() - lx - 24, 18), Qt::AlignLeft | Qt::AlignVCenter,
                       QString("%1  —  %2  (%3 %)").arg(m_donnees[i].etiquette).arg(formater(m_donnees[i].valeur))
                           .arg(QString::number(100.0 * m_donnees[i].valeur / total, 'f', 0)));
            ly += pasL;
        }
    }

    void changerSurvol(int idx) {
        if (idx == m_actif) return;
        m_actif = idx;
        m_survol->stop();
        m_survol->setStartValue(0.0);
        m_survol->setEndValue(1.0);
        m_survol->start();
        setCursor(idx >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
        update();
    }

    static QString formater(double v) {
        return QString::number(v, 'f', (std::fabs(v - std::round(v)) < 1e-9) ? 0 : 1);
    }

    static double niceMax(double v) {
        if (v <= 4) return 4;
        const double exp10 = std::pow(10.0, std::floor(std::log10(v)));
        const double f = v / exp10;
        double nf = (f <= 1) ? 1 : (f <= 2) ? 2 : (f <= 4) ? 4 : (f <= 8) ? 8 : 10;
        return nf * exp10;
    }

    QList<Point> m_donnees;
    Mode m_mode = Barres;
    QString m_titre;
    QVariantAnimation *m_anim = nullptr, *m_survol = nullptr;
    double m_prog = 0.0, m_lueur = 1.0;
    int m_actif = -1;
    QList<QRectF> m_zones;
    QPointF m_centre;
    double m_rayon = 0;
};


// ============================================================================
//  Écriture d'un vrai fichier Excel (.xlsx) sans bibliothèque externe
// ============================================================================
struct FeuilleXlsx {
    QString nom;
    QList<QVariantList> lignes;     // lignes[0] = en-têtes
    QList<int> largeurs;            // largeur des colonnes (en caractères), optionnel
    bool filtre = true;             // filtre automatique sur la ligne d'en-têtes
};


// ---------- CRC32 ----------
quint32 crc32Zip(const QByteArray &data)
{
    static quint32 table[256];
    static bool init = false;
    if (!init) {
        for (quint32 i = 0; i < 256; ++i) {
            quint32 c = i;
            for (int k = 0; k < 8; ++k)
                c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            table[i] = c;
        }
        init = true;
    }
    quint32 crc = 0xFFFFFFFFu;
    for (char ch : data)
        crc = table[(crc ^ quint8(ch)) & 0xFF] ^ (crc >> 8);
    return crc ^ 0xFFFFFFFFu;
}

void ecrire16(QByteArray &b, quint16 v) { b.append(char(v & 0xFF)); b.append(char((v >> 8) & 0xFF)); }
void ecrire32(QByteArray &b, quint32 v) { for (int i = 0; i < 4; ++i) b.append(char((v >> (8 * i)) & 0xFF)); }

struct EntreeZip { QString nom; QByteArray donnees; quint32 crc; quint32 offset; };

QByteArray construireZip(const QList<QPair<QString, QByteArray>> &fichiers)
{
    QByteArray zip;
    QList<EntreeZip> entrees;

    // Date/heure DOS fixe (évite toute dépendance à l'horloge)
    const quint16 dosTime = 0;
    const quint16 dosDate = (quint16)(((2026 - 1980) << 9) | (1 << 5) | 1);

    for (const auto &f : fichiers) {
        EntreeZip e;
        e.nom = f.first;
        e.donnees = f.second;
        e.crc = crc32Zip(f.second);
        e.offset = quint32(zip.size());
        const QByteArray nom = e.nom.toUtf8();

        ecrire32(zip, 0x04034b50);
        ecrire16(zip, 20);                  // version
        ecrire16(zip, 0x0800);              // UTF-8
        ecrire16(zip, 0);                   // méthode : stockage sans compression
        ecrire16(zip, dosTime);
        ecrire16(zip, dosDate);
        ecrire32(zip, e.crc);
        ecrire32(zip, quint32(e.donnees.size()));
        ecrire32(zip, quint32(e.donnees.size()));
        ecrire16(zip, quint16(nom.size()));
        ecrire16(zip, 0);
        zip.append(nom);
        zip.append(e.donnees);
        entrees.append(e);
    }

    const quint32 debutCentral = quint32(zip.size());
    for (const EntreeZip &e : entrees) {
        const QByteArray nom = e.nom.toUtf8();
        ecrire32(zip, 0x02014b50);
        ecrire16(zip, 20);
        ecrire16(zip, 20);
        ecrire16(zip, 0x0800);
        ecrire16(zip, 0);
        ecrire16(zip, dosTime);
        ecrire16(zip, dosDate);
        ecrire32(zip, e.crc);
        ecrire32(zip, quint32(e.donnees.size()));
        ecrire32(zip, quint32(e.donnees.size()));
        ecrire16(zip, quint16(nom.size()));
        ecrire16(zip, 0);
        ecrire16(zip, 0);
        ecrire16(zip, 0);
        ecrire16(zip, 0);
        ecrire32(zip, 0);
        ecrire32(zip, e.offset);
        zip.append(nom);
    }
    const quint32 tailleCentral = quint32(zip.size()) - debutCentral;

    ecrire32(zip, 0x06054b50);
    ecrire16(zip, 0);
    ecrire16(zip, 0);
    ecrire16(zip, quint16(entrees.size()));
    ecrire16(zip, quint16(entrees.size()));
    ecrire32(zip, tailleCentral);
    ecrire32(zip, debutCentral);
    ecrire16(zip, 0);
    return zip;
}

QString echapper(const QString &s)
{
    QString r;
    r.reserve(s.size());
    for (QChar c : s) {
        const ushort u = c.unicode();
        if (c == '&') r += "&amp;";
        else if (c == '<') r += "&lt;";
        else if (c == '>') r += "&gt;";
        else if (c == '"') r += "&quot;";
        else if (u < 0x20 && u != 9 && u != 10 && u != 13) continue;   // caractères interdits en XML
        else r += c;
    }
    return r;
}

QString nomColonne(int index)   // 0 -> A, 25 -> Z, 26 -> AA
{
    QString s;
    int n = index + 1;
    while (n > 0) {
        const int r = (n - 1) % 26;
        s.prepend(QChar('A' + r));
        n = (n - 1) / 26;
    }
    return s;
}

QString xmlFeuille(const FeuilleXlsx &f)
{
    int nbCol = 0;
    for (const QVariantList &l : f.lignes) nbCol = std::max(nbCol, int(l.size()));

    QString x;
    x += "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n";
    x += "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">";
    x += "<sheetViews><sheetView workbookViewId=\"0\">"
         "<pane ySplit=\"1\" topLeftCell=\"A2\" activePane=\"bottomLeft\" state=\"frozen\"/>"
         "</sheetView></sheetViews>";
    x += "<sheetFormatPr defaultRowHeight=\"18\"/>";
    if (!f.largeurs.isEmpty()) {
        x += "<cols>";
        for (int i = 0; i < f.largeurs.size(); ++i)
            x += QString("<col min=\"%1\" max=\"%1\" width=\"%2\" customWidth=\"1\"/>").arg(i + 1).arg(f.largeurs[i]);
        x += "</cols>";
    }
    x += "<sheetData>";
    for (int r = 0; r < f.lignes.size(); ++r) {
        x += QString("<row r=\"%1\">").arg(r + 1);
        const QVariantList &ligne = f.lignes[r];
        for (int c = 0; c < ligne.size(); ++c) {
            const QString ref = nomColonne(c) + QString::number(r + 1);
            const QVariant &v = ligne[c];
            const int style = (r == 0) ? 1 : 0;
            const int t = v.typeId();
            if (t == QMetaType::Int || t == QMetaType::LongLong || t == QMetaType::Double ||
                t == QMetaType::UInt || t == QMetaType::ULongLong) {
                x += QString("<c r=\"%1\" s=\"%2\"><v>%3</v></c>").arg(ref).arg(style).arg(v.toString());
            } else {
                x += QString("<c r=\"%1\" s=\"%2\" t=\"inlineStr\"><is><t xml:space=\"preserve\">%3</t></is></c>")
                         .arg(ref).arg(style).arg(echapper(v.toString()));
            }
        }
        x += "</row>";
    }
    x += "</sheetData>";
    if (f.filtre && !f.lignes.isEmpty() && nbCol > 0)
        x += QString("<autoFilter ref=\"A1:%1%2\"/>").arg(nomColonne(nbCol - 1)).arg(f.lignes.size());
    x += "</worksheet>";
    return x;
}

bool ecrireXlsx(const QString &fichier, const QList<FeuilleXlsx> &feuilles, QString *erreur)
{
    if (feuilles.isEmpty()) {
        if (erreur) *erreur = "Aucune feuille à écrire";
        return false;
    }

    QList<QPair<QString, QByteArray>> f;

    // [Content_Types].xml
    QString ct = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
                 "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
                 "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
                 "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
                 "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
                 "<Override PartName=\"/xl/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\"/>";
    for (int i = 0; i < feuilles.size(); ++i)
        ct += QString("<Override PartName=\"/xl/worksheets/sheet%1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>").arg(i + 1);
    ct += "</Types>";
    f.append({"[Content_Types].xml", ct.toUtf8()});

    // _rels/.rels
    f.append({"_rels/.rels",
              QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
                         "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
                         "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"xl/workbook.xml\"/>"
                         "</Relationships>")});

    // xl/workbook.xml
    QString wb = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
                 "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
                 "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"><sheets>";
    for (int i = 0; i < feuilles.size(); ++i) {
        QString nom = feuilles[i].nom;
        nom.remove(QRegularExpression("[\\\\/?*\\[\\]:]"));
        nom = nom.left(31);
        wb += QString("<sheet name=\"%1\" sheetId=\"%2\" r:id=\"rId%2\"/>").arg(echapper(nom)).arg(i + 1);
    }
    wb += "</sheets></workbook>";
    f.append({"xl/workbook.xml", wb.toUtf8()});

    // xl/_rels/workbook.xml.rels
    QString rels = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
                   "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">";
    for (int i = 0; i < feuilles.size(); ++i)
        rels += QString("<Relationship Id=\"rId%1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet%1.xml\"/>").arg(i + 1);
    rels += QString("<Relationship Id=\"rId%1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/>").arg(feuilles.size() + 1);
    rels += "</Relationships>";
    f.append({"xl/_rels/workbook.xml.rels", rels.toUtf8()});

    // xl/styles.xml : style 0 = normal, style 1 = en-tête (gras blanc sur fond bleu)
    f.append({"xl/styles.xml",
              QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
                         "<styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
                         "<fonts count=\"2\">"
                         "<font><sz val=\"11\"/><name val=\"Calibri\"/></font>"
                         "<font><b/><sz val=\"11\"/><color rgb=\"FFFFFFFF\"/><name val=\"Calibri\"/></font>"
                         "</fonts>"
                         "<fills count=\"3\">"
                         "<fill><patternFill patternType=\"none\"/></fill>"
                         "<fill><patternFill patternType=\"gray125\"/></fill>"
                         "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FF2563EB\"/><bgColor indexed=\"64\"/></patternFill></fill>"
                         "</fills>"
                         "<borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>"
                         "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>"
                         "<cellXfs count=\"2\">"
                         "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/>"
                         "<xf numFmtId=\"0\" fontId=\"1\" fillId=\"2\" borderId=\"0\" xfId=\"0\" applyFont=\"1\" applyFill=\"1\" applyAlignment=\"1\"><alignment horizontal=\"center\" vertical=\"center\"/></xf>"
                         "</cellXfs>"
                         "<cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles>"
                         "</styleSheet>")});

    for (int i = 0; i < feuilles.size(); ++i)
        f.append({QString("xl/worksheets/sheet%1.xml").arg(i + 1), xmlFeuille(feuilles[i]).toUtf8()});

    QFile out(fichier);
    if (!out.open(QIODevice::WriteOnly)) {
        if (erreur) *erreur = out.errorString();
        return false;
    }
    out.write(construireZip(f));
    out.close();
    return true;
}


// =====================  CONTRÔLE DE SAISIE  =====================
const QString kEditOk  = "QLineEdit { border: 1px solid #cbd5e1; border-radius: 6px; padding: 6px 8px; background-color: #ffffff; color: #0f172a; }";
const QString kEditErr = "QLineEdit { border: 2px solid #dc2626; border-radius: 6px; padding: 5px 7px; background-color: #fee2e2; color: #0f172a; }";

// Lettres uniquement (accents autorisés), espaces simples entre les mots
bool nomValide(const QString &t) {
    static const QRegularExpression rx("^\\p{L}+( \\p{L}+)*$");
    return rx.match(t.trimmed()).hasMatch();
}

// E-mail strict : partie locale + @ + domaine + "." + extension (2 lettres minimum)
bool emailValide(const QString &t) {
    static const QRegularExpression rx(
        "^[A-Za-z0-9]+([._%+-][A-Za-z0-9]+)*@([A-Za-z0-9]+(-[A-Za-z0-9]+)*\\.)+[A-Za-z]{2,}$");
    return rx.match(t).hasMatch();
}

// Téléphone : exactement 8 chiffres
bool telephoneValide(const QString &t) {
    static const QRegularExpression rx("^[0-9]{8}$");
    return rx.match(t).hasMatch();
}

// ID équipe : entier strictement positif
bool equipeValide(const QString &t) {
    static const QRegularExpression rx("^[1-9][0-9]{0,8}$");
    return rx.match(t).hasMatch();
}

// Identifiants : chiffres uniquement (1 à 9 chiffres)
bool idValide(const QString &t) {
    static const QRegularExpression rx("^[0-9]{1,9}$");
    return rx.match(t).hasMatch();
}

struct ChampSaisie {
    QLineEdit *edit = nullptr;
    QLabel *erreur = nullptr;
    QString messageVide;
    QString messageInvalide;
    bool optionnel = false;
    std::function<bool(const QString&)> valide;

    void montrer(const QString &m) {
        edit->setStyleSheet(kEditErr);
        erreur->setText("⚠ " + m);
        erreur->show();
    }
    void effacer() {
        edit->setStyleSheet(kEditOk);
        erreur->hide();
    }
    // retourne true si le champ est valide
    bool verifier(bool afficherSiVide) {
        const QString t = edit->text();
        if (t.trimmed().isEmpty()) {
            if (optionnel) { effacer(); return true; }
            if (afficherSiVide) montrer(messageVide); else effacer();
            return false;
        }
        if (!valide(t)) {
            montrer(messageInvalide);
            return false;
        }
        effacer();
        return true;
    }
};

void creerChamp(QDialog *dlg, QVBoxLayout *layout, const QString &titre, ChampSaisie &c,
                const QString &placeholder, const QString &msgVide, const QString &msgInvalide,
                std::function<bool(const QString&)> valide, bool optionnel = false)
{
    QLabel *lbl = new QLabel(titre, dlg);
    lbl->setStyleSheet("color: #334155; font-size: 12px; font-weight: 600;");

    c.edit = new QLineEdit(dlg);
    c.edit->setPlaceholderText(placeholder);
    c.edit->setStyleSheet(kEditOk);

    c.erreur = new QLabel(dlg);
    c.erreur->setStyleSheet("color: #dc2626; font-size: 11px; font-weight: bold;");
    c.erreur->hide();

    c.messageVide = msgVide;
    c.messageInvalide = msgInvalide;
    c.valide = valide;
    c.optionnel = optionnel;

    layout->addWidget(lbl);
    layout->addWidget(c.edit);
    layout->addWidget(c.erreur);

    ChampSaisie *pc = &c;
    QObject::connect(c.edit, &QLineEdit::textChanged, dlg, [pc]() { pc->verifier(false); });
}

const QString kDialogStyle =
    "QDialog { background-color: #ffffff; }"
    "QPushButton#dlgOk { background-color: #2563eb; color: white; padding: 9px 18px; border-radius: 8px; font-weight: bold; border: none; }"
    "QPushButton#dlgOk:hover { background-color: #1d4ed8; }"
    "QPushButton#dlgCancel { background-color: #ffffff; color: #0f172a; padding: 9px 18px; border-radius: 8px; font-weight: 600; border: 1px solid #cbd5e1; }"
    "QPushButton#dlgCancel:hover { background-color: #f1f5f9; }";


const QString kStyleCombo =
    "QComboBox { border: 1px solid #cbd5e1; border-radius: 6px; padding: 6px 8px; background-color: #ffffff; color: #0f172a; }"
    "QComboBox QAbstractItemView { background-color: #ffffff; color: #0f172a; selection-background-color: #2563eb; selection-color: #ffffff; }";

QComboBox *creerCombo(QDialog *dlg, QVBoxLayout *layout, const QString &titre)
{
    QLabel *lbl = new QLabel(titre, dlg);
    lbl->setStyleSheet("color: #334155; font-size: 12px; font-weight: 600;");
    QComboBox *cb = new QComboBox(dlg);
    cb->setStyleSheet(kStyleCombo);
    layout->addWidget(lbl);
    layout->addWidget(cb);
    return cb;
}

// Formulaire unique pour "Ajouter" et "Modifier" (contrôle de saisie complet).
// `enregistrer` écrit dans la base ; s'il retourne false, la fenêtre reste ouverte avec le message d'erreur.
bool afficherFormulaire(QWidget *parent, bool modification, const InfoParticipant &init,
                        const std::function<bool(const InfoParticipant &, QString &)> &enregistrer)
{
    QDialog dlg(parent);
    dlg.setWindowTitle(modification ? "Modifier le Participant" : "Ajouter un Participant");
    dlg.setMinimumWidth(440);
    dlg.setStyleSheet(kDialogStyle);

    QVBoxLayout *layout = new QVBoxLayout(&dlg);
    layout->setContentsMargins(25, 20, 25, 20);
    layout->setSpacing(4);

    ChampSaisie fId, fNom, fPrenom, fEmail, fTel;

    if (!modification) {
        creerChamp(&dlg, layout, "ID Participant :", fId, "Chiffres uniquement",
                   "L'ID est obligatoire !", "L'ID doit contenir uniquement des chiffres !", idValide);
        fId.edit->setEchoMode(QLineEdit::Password);          // ID masqué à l'écran
    }
    creerChamp(&dlg, layout, "Nom :", fNom, "Lettres uniquement",
               "Le nom est obligatoire !", "Le nom ne doit contenir que des lettres !", nomValide);
    creerChamp(&dlg, layout, "Prénom :", fPrenom, "Lettres uniquement",
               "Le prénom est obligatoire !", "Le prénom ne doit contenir que des lettres !", nomValide);
    creerChamp(&dlg, layout, "E-mail :", fEmail, "exemple@gmail.com",
               "L'e-mail est obligatoire !", "E-mail invalide (ex : nom@domaine.com) !", emailValide);
    creerChamp(&dlg, layout, "Téléphone :", fTel, "8 chiffres",
               "Le téléphone est obligatoire !", "Le téléphone doit contenir exactement 8 chiffres !", telephoneValide);
    // (pas de champ « ID équipe » : l'équipe est attribuée par la composition d'équipes)

    QComboBox *cbCompetence = creerCombo(&dlg, layout, "Compétence principale :");
    for (const QString &code : Metier::codesCompetences())
        cbCompetence->addItem(Metier::libelleCompetence(code), code);
    QComboBox *cbComp = creerCombo(&dlg, layout, "Compétition :");
    {
        QStringList noms;
        QSqlQuery qc("SELECT NOM FROM COMPETITION ORDER BY NOM");
        while (qc.next()) if (!qc.value(0).toString().trimmed().isEmpty()) noms << qc.value(0).toString();
        for (const QString &t : Metier::typesCompetition())
            if (!noms.contains(t)) noms << t;
        for (const QString &n : noms) cbComp->addItem(n, n);
    }
    QComboBox *cbNiveau = creerCombo(&dlg, layout, "Niveau :");
    for (int n = 1; n <= 3; ++n)
        cbNiveau->addItem(Metier::libelleNiveau(n), n);

    if (modification) {
        fNom.edit->setText(init.nom);
        fPrenom.edit->setText(init.prenom);
        fEmail.edit->setText(init.email);
        fTel.edit->setText(init.telephone);
        { const int ic2 = cbComp->findData(init.competition); if (ic2 >= 0) cbComp->setCurrentIndex(ic2); }
        const int ic = cbCompetence->findData(init.competence);
        if (ic >= 0) cbCompetence->setCurrentIndex(ic);
        const int in = cbNiveau->findData(init.niveau);
        if (in >= 0) cbNiveau->setCurrentIndex(in);
    }

    layout->addSpacing(10);
    QHBoxLayout *btns = new QHBoxLayout();
    btns->addStretch();
    QPushButton *btnAnnuler = new QPushButton("Annuler", &dlg);
    btnAnnuler->setObjectName("dlgCancel");
    QPushButton *btnOk = new QPushButton(modification ? "Modifier" : "Ajouter", &dlg);
    btnOk->setObjectName("dlgOk");
    btns->addWidget(btnAnnuler);
    btns->addWidget(btnOk);
    layout->addLayout(btns);

    QObject::connect(btnAnnuler, &QPushButton::clicked, &dlg, &QDialog::reject);

    bool resultat = false;
    QObject::connect(btnOk, &QPushButton::clicked, &dlg, [&]() {
        QList<ChampSaisie*> champs;
        if (!modification) champs << &fId;
        champs << &fNom << &fPrenom << &fEmail << &fTel;

        QLineEdit *premierInvalide = nullptr;
        for (ChampSaisie *ch : champs) {
            if (!ch->verifier(true) && !premierInvalide)
                premierInvalide = ch->edit;
        }
        if (premierInvalide) {
            premierInvalide->setFocus();
            return;
        }

        if (!modification) {
            QSqlQuery q;
            q.prepare("SELECT COUNT(*) FROM participant WHERE id_participant = :id");
            q.bindValue(":id", fId.edit->text().toInt());
            if (q.exec() && q.next() && q.value(0).toInt() > 0) {
                fId.montrer("Cet ID existe déjà !");
                fId.edit->setFocus();
                return;
            }
        }

        InfoParticipant r = init;
        if (!modification) r.id = fId.edit->text();
        r.nom = fNom.edit->text().trimmed();
        r.prenom = fPrenom.edit->text().trimmed();
        r.email = fEmail.edit->text();
        r.telephone = fTel.edit->text();
        r.competition = cbComp->currentData().toString();
        r.competence = cbCompetence->currentData().toString();
        r.niveau = cbNiveau->currentData().toInt();

        if (false) {                                         // (l'équipe ne se saisit plus ici)
            int effectif = Participant::effectifEquipe(r.idEquipe);
            if (modification && init.idEquipe == r.idEquipe) effectif -= 1;
            if (effectif >= kMaxEquipe) {
                return;
            }
        }

        QString erreur;
        if (enregistrer(r, erreur)) {
            QMessageBox::information(&dlg, "Succès", modification ? "Participant modifié avec succès !"
                                                                  : "Participant ajouté avec succès !");
            resultat = true;
            dlg.accept();
        } else {
            QMessageBox::critical(&dlg, "Erreur", QString(modification ? "Échec de la modification !" : "Échec d'ajout dans la base SQL !")
                                                      + "\n\n" + erreur);
        }
    });

    dlg.exec();
    return resultat;
}

// Petite "pastille" colorée centrée dans une cellule du tableau
QWidget *creerPastille(const QString &texte, const QString &fond, const QString &couleur, int largeur, const QString &infobulle = QString())
{
    QLabel *l = new QLabel(texte);
    l->setAlignment(Qt::AlignCenter);
    l->setStyleSheet(QString("QLabel { background-color: %1; color: %2; border-radius: 12px; font-weight: bold; font-size: 10px; padding: 0px 2px; }")
                         .arg(fond, couleur));
    l->setFixedSize(largeur, 24);
    if (!infobulle.isEmpty()) l->setToolTip(infobulle);

    QWidget *conteneur = new QWidget();
    QHBoxLayout *lay = new QHBoxLayout(conteneur);
    lay->setContentsMargins(2, 2, 2, 2);
    lay->setAlignment(Qt::AlignCenter);
    lay->addWidget(l);
    return conteneur;
}



// ============================================================================
//  THÈME COMMUN DES FENÊTRES MÉTIERS (bleu nuit du logo + accent orange)
// ============================================================================
const QString kStyleDialogue =
    "QDialog { background-color: #f1f5f9; }"
    "QLabel { color: #0f172a; background: transparent; }"
    "QScrollArea { border: none; background: transparent; }"
    "QScrollArea > QWidget > QWidget { background: transparent; }"
    "QTableWidget::item:hover { background: #eff6ff; }"
    "QTableWidget { background: #ffffff; border: 1px solid #e2e8f0; gridline-color: #f1f5f9; color: #1e293b; "
    "  alternate-background-color: #f8fafc; selection-background-color: #dbeafe; selection-color: #0f172a; }"
    "QHeaderView::section { background-color: #0d1b2a; color: #f8fafc; border: none; padding: 8px 6px; font-weight: bold; }"
    "QSpinBox, QComboBox, QLineEdit { border: 1px solid #cbd5e1; border-radius: 6px; padding: 6px 8px; background: #ffffff; color: #0f172a; }"
    "QComboBox QAbstractItemView { background: #ffffff; color: #0f172a; selection-background-color: #2563eb; selection-color: #ffffff; }"
    "QListWidget { background: #ffffff; border: 1px solid #e2e8f0; border-radius: 8px; color: #0f172a; padding: 4px; }"
    "QListWidget::item { padding: 9px 10px; border-radius: 6px; }"
    "QListWidget::item:selected { background: #dbeafe; color: #0f172a; }"
    "QListWidget::item:hover { background: #f1f5f9; }"
    "QTabWidget::pane { border: none; background: transparent; }"
    "QTabBar::tab { background: transparent; color: #64748b; padding: 9px 16px; border: none; border-bottom: 3px solid transparent; font-weight: 600; }"
    "QTabBar::tab:selected { color: #0d1b2a; border-bottom: 3px solid #f26b0f; }"
    "QTabBar::tab:hover { color: #2563eb; }";

struct Fenetre {
    std::unique_ptr<QDialog> dlg;
    QVBoxLayout *corps = nullptr;
};

// Fenêtre avec bandeau bleu nuit (titre + sous-titre) et corps blanc cassé
Fenetre creerFenetre(QWidget *parent, const QString &titre, const QString &sousTitre, int largeur, int hauteur)
{
    Fenetre f;
    f.dlg.reset(new QDialog(parent));
    QDialog *dlg = f.dlg.get();
    dlg->setWindowTitle(titre);
    dlg->resize(largeur, hauteur);
    dlg->setStyleSheet(kStyleDialogue);

    QVBoxLayout *root = new QVBoxLayout(dlg);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    QFrame *entete = new QFrame(dlg);
    entete->setObjectName("entete");
    entete->setStyleSheet("QFrame#entete { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #0d1b2a, stop:0.65 #12294a, stop:1 #1d3f72); border-bottom: 3px solid #f26b0f; }");
    QVBoxLayout *el = new QVBoxLayout(entete);
    el->setContentsMargins(24, 16, 24, 14);
    el->setSpacing(3);
    QLabel *t = new QLabel(titre, entete);
    t->setStyleSheet("color: #ffffff; font-size: 19px; font-weight: bold; background: transparent;");
    el->addWidget(t);
    if (!sousTitre.isEmpty()) {
        QLabel *s = new QLabel(sousTitre, entete);
        s->setWordWrap(true);
        s->setStyleSheet("color: #94a3b8; font-size: 12px; background: transparent;");
        el->addWidget(s);
    }
    root->addWidget(entete);

    QWidget *corps = new QWidget(dlg);
    f.corps = new QVBoxLayout(corps);
    f.corps->setContentsMargins(24, 16, 24, 18);
    f.corps->setSpacing(12);
    root->addWidget(corps, 1);
    Fx::fondu(dlg);
    return f;
}

QPushButton *bouton(const QString &texte, bool primaire, QWidget *parent = nullptr)
{
    QPushButton *b = new QPushButton(texte, parent);
    b->setCursor(Qt::PointingHandCursor);
    if (primaire)
        b->setStyleSheet("QPushButton { background-color: #2563eb; color: white; padding: 9px 20px; border-radius: 8px; font-weight: bold; border: none; }"
                         "QPushButton:hover { background-color: #1d4ed8; }"
                         "QPushButton:disabled { background-color: #cbd5e1; color: #f8fafc; }");
    else
        b->setStyleSheet("QPushButton { background-color: #ffffff; color: #0f172a; padding: 9px 20px; border-radius: 8px; font-weight: 600; border: 1px solid #cbd5e1; }"
                         "QPushButton:hover { background-color: #e2e8f0; }"
                         "QPushButton:disabled { color: #94a3b8; background-color: #f1f5f9; }");
    Fx::soulever(b, primaire ? QColor(37, 99, 235) : QColor(13, 27, 42), 4, 18, 4);
    return b;
}

QLabel *badge(const QString &texte, const QString &fond, const QString &couleur)
{
    QLabel *l = new QLabel(texte);
    l->setAlignment(Qt::AlignCenter);
    l->setStyleSheet(QString("QLabel { background-color: %1; color: %2; border-radius: 9px; padding: 2px 10px; font-size: 11px; font-weight: bold; }")
                         .arg(fond, couleur));
    return l;
}

QFrame *carteKpi(const QString &titre, const QString &valeur, const QString &couleur)
{
    QFrame *f = new QFrame();
    f->setObjectName("kpi");
    f->setStyleSheet(QString("QFrame#kpi { background-color: #ffffff; border: 1px solid #e2e8f0; border-left: 4px solid %1; border-radius: 10px; }").arg(couleur));
    QVBoxLayout *l = new QVBoxLayout(f);
    l->setContentsMargins(16, 10, 16, 10);
    l->setSpacing(0);
    QLabel *t = new QLabel(titre);
    t->setStyleSheet("color: #64748b; font-size: 11px; font-weight: 600;");
    QLabel *v = new QLabel(valeur);
    v->setStyleSheet(QString("color: %1; font-size: 24px; font-weight: bold;").arg(couleur));
    l->addWidget(t);
    l->addWidget(v);
    {   // la valeur « grimpe » de 0 jusqu'au chiffre final
        bool num = false;
        const QString brut = valeur;
        const QString suffixe = brut.contains("/ 100") ? " / 100" : (brut.contains('%') ? "%" : QString());
        const double cible = QString(brut).remove('%').remove("/ 100").trimmed().toDouble(&num);
        if (num) Fx::compter(v, cible, suffixe, 800);
    }
    Fx::soulever(f, QColor(13, 27, 42), 6, 24, 6);
    return f;
}

void viderLayout(QLayout *l)
{
    while (QLayoutItem *it = l->takeAt(0)) {
        if (QWidget *w = it->widget()) w->deleteLater();
        if (QLayout *sub = it->layout()) { viderLayout(sub); }
        delete it;
    }
}

QTableWidgetItem *cellule(const QString &texte, Qt::Alignment al = Qt::AlignVCenter | Qt::AlignLeft)
{
    QTableWidgetItem *it = new QTableWidgetItem(texte);
    it->setTextAlignment(al);
    it->setFlags(it->flags() & ~Qt::ItemIsEditable);
    return it;
}

void configurerTable(QTableWidget *t)
{
    t->verticalHeader()->setVisible(false);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setAlternatingRowColors(true);
    t->setShowGrid(false);
    t->verticalHeader()->setDefaultSectionSize(36);
    t->horizontalHeader()->setHighlightSections(false);
}

QString desktop() { return QStandardPaths::writableLocation(QStandardPaths::DesktopLocation); }

QString mailto(const QStringList &bcc, const QString &sujet, const QString &corps)
{
    QString url = "mailto:?subject=" + QString::fromUtf8(QUrl::toPercentEncoding(sujet));
    if (!bcc.isEmpty())
        url += "&bcc=" + QString::fromUtf8(QUrl::toPercentEncoding(bcc.join(","), "@,"));
    url += "&body=" + QString::fromUtf8(QUrl::toPercentEncoding(corps));
    return url;
}

QString nomCompetenceAffiche(const InfoParticipant &p)
{
    return p.competence.isEmpty() ? QString("-") : Metier::libelleCompetence(p.competence);
}

void couleursStatut(const QString &statut, QString &fond, QString &texte)
{
    fond = "#e2e8f0"; texte = "#475569";
    if (statut == "AFFECTE")      { fond = "#dbeafe"; texte = "#1e40af"; }
    else if (statut == "VALIDE")  { fond = "#dcfce7"; texte = "#166534"; }
    else if (statut == "INACTIF") { fond = "#fee2e2"; texte = "#991b1b"; }
}

QString dateTexte(const QDate &d) { return d.isValid() ? d.toString("dd/MM/yyyy") : QString("-"); }

// Participants d'une équipe (données SQL réelles)
QList<InfoParticipant> membresEquipe(int idEquipe)
{
    QList<InfoParticipant> res;
    if (idEquipe <= 0) return res;
    for (const InfoParticipant &p : Participant::lister())
        if (p.idEquipe == idEquipe) res.append(p);
    return res;
}

QString etatEquipe(int effectif)
{
    if (effectif >= kMinEquipe) return "Complète";
    return QString("Incomplète (%1 membre%2 manquant%2)")
        .arg(kMinEquipe - effectif).arg(kMinEquipe - effectif > 1 ? "s" : "");
}

QString pastilleInitiales(const InfoParticipant &p)
{
    return (p.prenom.left(1) + p.nom.left(1)).toUpper();
}

QLabel *avatar(const InfoParticipant &p, const QString &fond = "#0d1b2a")
{
    QLabel *a = new QLabel(pastilleInitiales(p));
    a->setFixedSize(30, 30);
    a->setAlignment(Qt::AlignCenter);
    a->setStyleSheet(QString("QLabel { background-color: %1; color: #ffffff; border-radius: 15px; font-weight: bold; font-size: 11px; }").arg(fond));
    return a;
}

// Noms d'équipes lisibles (l'ID technique reste caché) : « Équipe Data / IA #2 » = 2e équipe de compétence Data / IA
QString competenceDominante(const QList<InfoParticipant> &membres)
{
    QMap<QString, int> n;
    for (const InfoParticipant &m : membres)
        if (!m.competence.trimmed().isEmpty()) n[Metier::libelleCompetence(m.competence)]++;
    QString best; int max = 0;
    for (auto it = n.constBegin(); it != n.constEnd(); ++it)
        if (it.value() > max) { max = it.value(); best = it.key(); }
    return best.isEmpty() ? QString("Mixte") : best;
}

QMap<int, QString> nomsEquipesExistantes(const QList<InfoParticipant> &tous, QMap<QString, int> *compteurs = nullptr)
{
    QMap<int, QList<InfoParticipant>> parEquipe;
    for (const InfoParticipant &p : tous)
        if (p.aEquipe() && p.statut != "INACTIF") parEquipe[p.idEquipe].append(p);
    QMap<int, QString> noms;
    QMap<QString, int> compte;
    for (auto it = parEquipe.constBegin(); it != parEquipe.constEnd(); ++it) {   // ids croissants
        const QString c = competenceDominante(it.value());
        noms[it.key()] = QString("Équipe %1 #%2").arg(c).arg(++compte[c]);
    }
    if (compteurs) *compteurs = compte;
    return noms;
}

QColor couleurDeLibelle(const QString &libelle) { return Fx::couleurCompetence(libelle); }

// ============================================================================
//  MÉTIER 1 : composition intelligente des équipes (minimum 4 membres)
// ============================================================================
QFrame *carteEquipe(const Metier::EquipeProposee &eq, const QString &nomEquipe)
{
    QFrame *f = new QFrame();
    f->setObjectName("carte");
    const QColor coul = couleurDeLibelle(eq.competence);
    f->setStyleSheet(QString("QFrame#carte { background-color: #ffffff; border: 1px solid #e2e8f0; border-left: 5px solid %1; border-radius: 12px; }").arg(coul.name()));
    QVBoxLayout *l = new QVBoxLayout(f);
    l->setContentsMargins(16, 12, 16, 12);
    l->setSpacing(8);

    QHBoxLayout *haut = new QHBoxLayout();
    QLabel *titre = new QLabel(nomEquipe);
    titre->setStyleSheet("font-size: 15px; font-weight: bold; color: #0d1b2a;");
    haut->addWidget(titre);

    QString fond = "#dbeafe", texte = "#1e40af", libelle = "Nouvelle équipe";
    if (eq.etat == "Complétée")      { fond = "#dcfce7"; texte = "#166534"; libelle = "Équipe complétée"; }
    else if (eq.etat == "Incomplète") { fond = "#ffedd5"; texte = "#9a3412"; libelle = "Reste incomplète"; }
    haut->addWidget(badge(libelle, fond, texte));
    if (!eq.competence.isEmpty()) haut->addWidget(badge("Compétence : " + eq.competence, "#ede9fe", "#5b21b6"));
    haut->addStretch();
    QLabel *score = new QLabel(QString("Compatibilité <b>%1</b> / 100").arg(eq.score));
    score->setStyleSheet("color: #475569; font-size: 12px;");
    haut->addWidget(score);
    l->addLayout(haut);

    QLabel *info = new QLabel(QString("%1 membre(s)  ·  niveau moyen %2  ·  %3 compétence(s) différente(s)")
                                  .arg(eq.membres.size()).arg(QString::number(eq.niveauMoyen, 'f', 1)).arg(eq.nbCompetences));
    info->setStyleSheet("color: #64748b; font-size: 11px;");
    QHBoxLayout *ligneInfo = new QHBoxLayout();
    ligneInfo->addWidget(info);
    ligneInfo->addStretch();
    ligneInfo->addWidget(new Fx::Sieges(eq.membres.size(), kMaxEquipe, kMinEquipe, coul));
    l->addLayout(ligneInfo);

    QFrame *ligne = new QFrame();
    ligne->setFixedHeight(1);
    ligne->setStyleSheet("background-color: #e2e8f0;");
    l->addWidget(ligne);

    for (int i = 0; i < eq.membres.size(); ++i) {
        const InfoParticipant &m = eq.membres[i];
        const bool nouveau = i < eq.nouveau.size() && eq.nouveau[i];
        QHBoxLayout *r = new QHBoxLayout();
        r->setSpacing(10);
        r->addWidget(avatar(m, nouveau ? "#2563eb" : "#64748b"));
        QLabel *nom = new QLabel(m.nomComplet());
        nom->setStyleSheet("font-weight: 600; color: #0f172a;");
        r->addWidget(nom);
        r->addStretch();
        r->addWidget(badge(nomCompetenceAffiche(m), "#f1f5f9", "#334155"));
        r->addWidget(badge(Metier::libelleNiveau(m.niveau), "#f1f5f9", "#334155"));
        QLabel *tag = new QLabel(nouveau ? (m.aEquipe() ? "déplacé" : "à affecter") : "déjà membre");
        tag->setFixedWidth(80);
        tag->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        tag->setStyleSheet(nouveau ? "color: #2563eb; font-size: 11px; font-weight: bold;" : "color: #94a3b8; font-size: 11px;");
        r->addWidget(tag);
        l->addLayout(r);
    }
    Fx::soulever(f, coul, 4, 22, 5);
    return f;
}

bool compositionEquipes(QWidget *parent)
{
    const QList<InfoParticipant> tous = Participant::lister();
    int sans = 0;
    QMap<int, int> effectifs;
    for (const InfoParticipant &p : tous) {
        if (p.statut == "INACTIF") continue;
        if (p.aEquipe()) effectifs[p.idEquipe]++; else sans++;
    }
    int incompletes = 0;
    for (auto it = effectifs.constBegin(); it != effectifs.constEnd(); ++it)
        if (it.value() < kMinEquipe) incompletes++;

    if (sans == 0) {
        QMessageBox::information(parent, "Composition d'équipes",
                                 incompletes > 0
                                     ? QString("%1 équipe(s) ont moins de %2 membres, mais aucun participant sans équipe n'est disponible pour les compléter.\n"
                                               "Ajoutez de nouveaux participants (sans ID équipe).").arg(incompletes).arg(kMinEquipe)
                                     : QString("Tous les participants actifs ont déjà une équipe de %1 membres ou plus.").arg(kMinEquipe));
        return false;
    }

    bool modifie = false;
    Fenetre fen = creerFenetre(parent, "Composition intelligente des équipes",
        QString("Règle : chaque équipe doit avoir au minimum %1 participants (maximum %2). "
                "Les équipes sont composées par compétence : on complète d'abord les équipes incomplètes, puis on crée de nouvelles équipes.")
            .arg(kMinEquipe).arg(kMaxEquipe), 860, 660);
    QDialog *dlg = fen.dlg.get();
    QVBoxLayout *corps = fen.corps;

    const int premierId = Participant::prochainIdEquipe();     // l'ID technique est choisi automatiquement (jamais affiché)

    QLabel *resume = new QLabel();
    resume->setTextFormat(Qt::RichText);
    resume->setStyleSheet("color: #334155; font-size: 12px;");
    corps->addWidget(resume);

    QScrollArea *scroll = new QScrollArea();
    scroll->setWidgetResizable(true);
    QWidget *contenu = new QWidget();
    QVBoxLayout *zone = new QVBoxLayout(contenu);
    zone->setContentsMargins(0, 0, 6, 0);
    zone->setSpacing(10);
    scroll->setWidget(contenu);
    corps->addWidget(scroll, 1);

    QHBoxLayout *boutons = new QHBoxLayout();
    boutons->addStretch();
    QPushButton *btnFermer = bouton("Fermer", false);
    QPushButton *btnAppliquer = bouton("Appliquer cette composition", true);
    boutons->addWidget(btnFermer);
    boutons->addWidget(btnAppliquer);
    corps->addLayout(boutons);

    Metier::ResultatComposition res;

    auto reconstruire = [&]() {
        res = Metier::composerEquipes(tous, kMinEquipe, premierId);
        viderLayout(zone);
        int aAffecter = 0, nouvelles = 0, completees = 0;
        QMap<QString, int> compteurs;
        const QMap<int, QString> noms = nomsEquipesExistantes(tous, &compteurs);
        for (const Metier::EquipeProposee &eq : res.equipes) {
            QString nom = noms.value(eq.idEquipe);
            if (nom.isEmpty()) nom = QString("Équipe %1 #%2").arg(eq.competence).arg(++compteurs[eq.competence]);
            zone->addWidget(carteEquipe(eq, nom));
            aAffecter += eq.nbNouveaux();
            if (eq.existante) completees++; else nouvelles++;
        }
        if (!res.enAttente.isEmpty()) {
            QFrame *f = new QFrame();
            f->setObjectName("attente");
            f->setStyleSheet("QFrame#attente { background-color: #fff7ed; border: 1px dashed #fb923c; border-radius: 12px; }");
            QVBoxLayout *l = new QVBoxLayout(f);
            l->setContentsMargins(16, 12, 16, 12);
            QLabel *t = new QLabel(QString("<b>En attente (%1)</b>").arg(res.enAttente.size()));
            t->setStyleSheet("color: #9a3412; font-size: 14px;");
            l->addWidget(t);
            QStringList noms;
            for (const InfoParticipant &p : res.enAttente) noms << p.nomComplet();
            QLabel *n = new QLabel(noms.join("  ·  "));
            n->setWordWrap(true);
            n->setStyleSheet("color: #7c2d12;");
            l->addWidget(n);
            QString raison;
            if (res.sansCompetence > 0)
                raison += QString("%1 participant(s) n'ont pas de compétence renseignée : modifiez leur fiche (icône crayon) pour choisir leur compétence. ")
                              .arg(res.sansCompetence);
            if (res.enAttente.size() > res.sansCompetence)
                raison += QString("Les autres attendent d'autres participants de leur compétence : une équipe doit avoir au moins %1 membres.").arg(kMinEquipe);
            QLabel *m = new QLabel(raison);
            m->setWordWrap(true);
            m->setStyleSheet("color: #9a3412; font-size: 11px;");
            l->addWidget(m);
            zone->addWidget(f);
        }
        zone->addStretch();
        resume->setText(QString("<b>%1</b> participant(s) à affecter  ·  <b>%2</b> équipe(s) existante(s) complétée(s)  ·  "
                                "<b>%3</b> nouvelle(s) équipe(s)  ·  <b>%4</b> en attente%5")
                            .arg(aAffecter).arg(completees).arg(nouvelles).arg(res.enAttente.size())
                            .arg(res.equipesReorganisees > 0 ? QString("  ·  <b>%1</b> équipe(s) mixte(s) réorganisée(s) par compétence").arg(res.equipesReorganisees) : QString()));
        btnAppliquer->setEnabled(aAffecter > 0);
    };
    reconstruire();

    QObject::connect(btnAppliquer, &QPushButton::clicked, dlg, [&]() {
        QList<QPair<QString, int>> affectations;
        for (const Metier::EquipeProposee &eq : res.equipes) {
            for (int i = 0; i < eq.membres.size(); ++i)
                if (i < eq.nouveau.size() && eq.nouveau[i])
                    affectations.append({eq.membres[i].id, eq.idEquipe});
        }
        if (affectations.isEmpty()) return;

        QSqlDatabase db = QSqlDatabase::database();
        const bool tx = db.transaction();
        bool ok = true;
        for (const auto &a : affectations)
            if (!Participant::affecterEquipe(a.first, a.second)) { ok = false; break; }
        if (tx) { if (ok) db.commit(); else db.rollback(); }

        if (ok) {
            modifie = true;
            QMessageBox::information(dlg, "Succès",
                QString("%1 participant(s) affecté(s). Ils passent au statut « Affecté ».").arg(affectations.size()));
            dlg->accept();
        } else {
            QMessageBox::critical(dlg, "Erreur", "L'affectation a échoué, aucune modification n'a été enregistrée.");
        }
    });
    QObject::connect(btnFermer, &QPushButton::clicked, dlg, &QDialog::reject);
    dlg->exec();
    return modifie;
}

// Choix du mode d'affectation : 1 = automatique (par compétence), 2 = manuel, 0 = annulé
int choisirModeAffectation(QWidget *parent, const QString &nomSelection)
{
    Fenetre fen = creerFenetre(parent, "Affecter à une équipe",
                               "Trois façons de former les équipes : automatique par compétence, tableau glisser-déposer, ou choix manuel.", 900, 400);
    QDialog *dlg = fen.dlg.get();
    int resultat = 0;

    auto carte = [&](const QString &icone, const QString &titre, const QString &texte, const QString &couleur, int valeur) {
        QPushButton *b = new QPushButton();
        b->setCursor(Qt::PointingHandCursor);
        b->setMinimumHeight(170);
        b->setStyleSheet(QString("QPushButton { background: #ffffff; border: 2px solid #e2e8f0; border-top: 5px solid %1; border-radius: 14px; }"
                                 "QPushButton:hover { background: #f8fafc; border-color: %1; }").arg(couleur));
        QVBoxLayout *bl = new QVBoxLayout(b);
        bl->setContentsMargins(16, 14, 16, 14);
        QLabel *ic = new QLabel(icone);
        ic->setAlignment(Qt::AlignCenter);
        ic->setStyleSheet(QString("font-size: 30px; color: %1; background: transparent;").arg(couleur));
        QLabel *ti = new QLabel(titre);
        ti->setAlignment(Qt::AlignCenter);
        ti->setStyleSheet("font-size: 16px; font-weight: bold; color: #0d1b2a; background: transparent;");
        QLabel *tx = new QLabel(texte);
        tx->setAlignment(Qt::AlignCenter);
        tx->setWordWrap(true);
        tx->setStyleSheet("font-size: 12px; color: #475569; background: transparent;");
        for (QLabel *l : {ic, ti, tx}) l->setAttribute(Qt::WA_TransparentForMouseEvents);
        bl->addWidget(ic);
        bl->addWidget(ti);
        bl->addWidget(tx);
        bl->addStretch();
        Fx::soulever(b, QColor(couleur), 6, 30, 8);
        QObject::connect(b, &QPushButton::clicked, dlg, [&resultat, dlg, valeur]() { resultat = valeur; dlg->accept(); });
        return b;
    };
    int nbSans = 0;
    for (const InfoParticipant &p : Participant::lister()) if (p.statut != "INACTIF" && !p.aEquipe()) nbSans++;
    const QString sans = nbSans > 0 ? QString("\n\n🟢 %1 participant(s) sans équipe").arg(nbSans) : QString("\n\n✔ Tous les participants ont une équipe");
    QHBoxLayout *cartes = new QHBoxLayout();
    cartes->setSpacing(16);
    cartes->addWidget(carte("⚡", "Automatique", "Les participants sans équipe sont répartis par compétence (4 à 6 par équipe)." + sans, "#2563eb", 1));
    cartes->addWidget(carte("🗂", "Tableau des équipes", "Voir toutes les équipes et leur effectif, puis glisser-déposer les participants d'une équipe à l'autre.", "#16a34a", 3));
    cartes->addWidget(carte("✋", "Manuel",
                            nomSelection.isEmpty() ? "Vous choisissez un participant (🟢 sans équipe ou 🔵 déjà placé) et l'équipe qui l'accueille." + sans
                                                   : QString("Vous choisissez l'équipe de %1 (ou un autre participant).").arg(nomSelection) + sans,
                            "#f26b0f", 2));
    fen.corps->addLayout(cartes, 1);
    QPushButton *annuler = bouton("Annuler", false);
    QHBoxLayout *bas = new QHBoxLayout();
    bas->addStretch();
    bas->addWidget(annuler);
    fen.corps->addLayout(bas);
    QObject::connect(annuler, &QPushButton::clicked, dlg, &QDialog::reject);
    dlg->exec();
    return resultat;
}

// Affectation manuelle : on choisit UN participant et UNE équipe (par nom, sans ID) ; une équipe ne dépasse pas kMaxEquipe
bool affecterManuellement(QWidget *parent, const QString &idPreselection)
{
    const QList<InfoParticipant> tous = Participant::lister();
    QMap<QString, int> compteurs;
    const QMap<int, QString> noms = nomsEquipesExistantes(tous, &compteurs);
    QMap<int, int> effectifs;
    QMap<int, QList<InfoParticipant>> membres;
    for (const InfoParticipant &p : tous)
        if (p.aEquipe() && p.statut != "INACTIF") { effectifs[p.idEquipe]++; membres[p.idEquipe].append(p); }

    Fenetre fen = creerFenetre(parent, "Affectation manuelle",
                               QString("Choisissez un participant et l'équipe qui l'accueille (maximum %1 membres par équipe).").arg(kMaxEquipe), 600, 470);
    QDialog *dlg = fen.dlg.get();
    QVBoxLayout *corps = fen.corps;

    corps->addWidget(new QLabel("<b>Participant</b>"));
    int nbSansEquipe = 0;
    for (const InfoParticipant &p : tous) if (p.statut != "INACTIF" && !p.aEquipe()) nbSansEquipe++;
    QHBoxLayout *ligneRecherche = new QHBoxLayout();
    QLineEdit *recherche = new QLineEdit();
    recherche->setPlaceholderText("🔍  Rechercher : nom, prénom, e-mail, téléphone, compétence...");
    recherche->setClearButtonEnabled(true);
    QComboBox *cbFiltre = new QComboBox();
    cbFiltre->addItem(QString("🟢 Sans équipe (%1)").arg(nbSansEquipe), "sans");
    cbFiltre->addItem("Tous les participants", "tous");
    ligneRecherche->addWidget(recherche, 1);
    ligneRecherche->addWidget(cbFiltre);
    corps->addLayout(ligneRecherche);
    QComboBox *cbPart = new QComboBox();
    corps->addWidget(cbPart);

    // pré-sélection : si le participant choisi dans le tableau a déjà une équipe, on montre « Tous » pour qu'il reste visible
    bool preDansEquipe = false;
    for (const InfoParticipant &p : tous) if (p.id == idPreselection && p.aEquipe()) preDansEquipe = true;
    if (nbSansEquipe == 0 || preDansEquipe) cbFiltre->setCurrentIndex(1);

    corps->addWidget(new QLabel("<b>Équipe</b>"));
    QComboBox *cbEq = new QComboBox();
    corps->addWidget(cbEq);

    QFrame *apercu = new QFrame();
    apercu->setObjectName("apercu");
    apercu->setStyleSheet("QFrame#apercu { background: #ffffff; border: 1px solid #e2e8f0; border-radius: 12px; }");
    QVBoxLayout *al = new QVBoxLayout(apercu);
    QLabel *aTitre = new QLabel();
    aTitre->setStyleSheet("font-size: 14px; font-weight: bold; color: #0d1b2a;");
    QLabel *aMembres = new QLabel();
    aMembres->setWordWrap(true);
    aMembres->setStyleSheet("color: #475569; font-size: 12px;");
    QLabel *aAlerte = new QLabel();
    aAlerte->setWordWrap(true);
    QWidget *siegesZone = new QWidget();
    QHBoxLayout *sl = new QHBoxLayout(siegesZone);
    sl->setContentsMargins(0, 0, 0, 0);
    al->addWidget(aTitre);
    al->addWidget(siegesZone);
    al->addWidget(aMembres);
    al->addWidget(aAlerte);
    corps->addWidget(apercu);
    corps->addStretch();

    QHBoxLayout *boutons = new QHBoxLayout();
    boutons->addStretch();
    QPushButton *btnAnnuler = bouton("Annuler", false);
    QPushButton *btnOk = bouton("Affecter", true);
    boutons->addWidget(btnAnnuler);
    boutons->addWidget(btnOk);
    corps->addLayout(boutons);

    auto infoParId = [&](const QString &id) -> InfoParticipant {
        for (const InfoParticipant &p : tous) if (p.id == id) return p;
        return InfoParticipant();
    };

    auto remplirParticipants = [&]() {
        const QString gardeId = cbPart->currentData().toString();
        const QString f = cbFiltre->currentData().toString();
        const QStringList mots = recherche->text().trimmed().toLower().split(' ', Qt::SkipEmptyParts);
        cbPart->blockSignals(true);
        cbPart->clear();
        int idx = 0;
        for (const InfoParticipant &p : tous) {
            if (p.statut == "INACTIF") continue;
            if (f == "sans" && p.aEquipe()) continue;
            const QString foin = (p.nom + " " + p.prenom + " " + p.prenom + " " + p.nom + " " + p.email + " " + p.telephone + " "
                                  + nomCompetenceAffiche(p) + " " + p.id).toLower();
            bool ok = true;
            for (const QString &m : mots) if (!foin.contains(m)) { ok = false; break; }
            if (!ok) continue;
            const QString marque = p.aEquipe() ? QString("🔵 déjà dans %1").arg(noms.value(p.idEquipe, "une équipe")) : QString("🟢 sans équipe");
            if (p.id == gardeId || (gardeId.isEmpty() && p.id == idPreselection)) idx = cbPart->count();
            cbPart->addItem(QString("%1  ·  %2  ·  %3").arg(p.nomComplet(), nomCompetenceAffiche(p), marque), p.id);
        }
        if (cbPart->count() == 0) cbPart->addItem("Aucun participant ne correspond", QString());
        cbPart->setCurrentIndex(idx);
        cbPart->blockSignals(false);
    };

    // la liste des équipes dépend du participant choisi
    auto remplirEquipes = [&]() {
        const InfoParticipant p = infoParId(cbPart->currentData().toString());
        cbEq->blockSignals(true);
        cbEq->clear();
        int select = -1;
        for (auto it = noms.constBegin(); it != noms.constEnd(); ++it) {
            const int n = effectifs.value(it.key()) - (p.idEquipe == it.key() ? 1 : 0);
            const bool pleine = n >= kMaxEquipe;
            cbEq->addItem(QString("%1  (%2/%3)%4").arg(it.value()).arg(effectifs.value(it.key())).arg(kMaxEquipe)
                              .arg(p.idEquipe == it.key() ? "  ← actuelle" : (pleine ? "  — complète" : "")), it.key());
            if (pleine && p.idEquipe != it.key()) {
                QStandardItem *si = qobject_cast<QStandardItemModel *>(cbEq->model())->item(cbEq->count() - 1);
                if (si) si->setEnabled(false);
            }
            if (p.idEquipe == it.key()) select = cbEq->count() - 1;
            // participant sans équipe : on propose d'office une équipe de sa compétence qui a encore de la place
            if (select < 0 && !p.aEquipe() && !pleine && competenceDominante(membres.value(it.key())) == nomCompetenceAffiche(p))
                select = cbEq->count() - 1;
        }
        cbEq->addItem("➕  Créer une nouvelle équipe", 0);
        cbEq->setCurrentIndex(select >= 0 ? select : cbEq->count() - 1);
        cbEq->blockSignals(false);
    };

    auto majApercu = [&]() {
        const InfoParticipant p = infoParId(cbPart->currentData().toString());
        const int idEq = cbEq->currentData().toInt();
        const QString libP = nomCompetenceAffiche(p);
        QString nom;
        QList<InfoParticipant> ms;
        QString compEq = libP;
        if (idEq > 0) {
            nom = noms.value(idEq);
            ms = membres.value(idEq);
            compEq = competenceDominante(ms);
        } else {
            nom = QString("Nouvelle équipe %1 #%2").arg(libP).arg(compteurs.value(libP) + 1);
        }
        int n = ms.size();
        bool dejaDedans = false;
        for (const InfoParticipant &m : ms) if (m.id == p.id) dejaDedans = true;
        if (!dejaDedans) n += 1;
        aTitre->setText(nom);
        QLayoutItem *it;
        while ((it = sl->takeAt(0))) { if (it->widget()) it->widget()->deleteLater(); delete it; }
        const QColor c = couleurDeLibelle(compEq);
        sl->addWidget(new Fx::Sieges(n, kMaxEquipe, kMinEquipe, c));
        sl->addWidget(new QLabel(QString("<b>%1</b> / %2 membres après l'affectation").arg(n).arg(kMaxEquipe)));
        sl->addStretch();
        QStringList noms2;
        for (const InfoParticipant &m : ms) noms2 << (m.id == p.id ? m.nomComplet() + " (déjà là)" : m.nomComplet());
        aMembres->setText(ms.isEmpty() ? "Aucun membre pour l'instant." : "Membres actuels : " + noms2.join("  ·  "));
        QString alerte;
        QString style = "color: #9a3412; font-size: 12px;";
        if (idEq > 0 && compEq != libP && compEq != "Mixte")
            alerte = QString("⚠ Cette équipe est de compétence « %1 » alors que %2 est en « %3 ». L'affectation reste possible.")
                         .arg(compEq, p.prenom, libP);
        if (p.aEquipe() && p.idEquipe != idEq)
            alerte += QString("%1⚠ %2 est déjà dans « %3 » : l'affectation le DÉPLACERA vers cette équipe.")
                          .arg(alerte.isEmpty() ? "" : "\n").arg(p.prenom, noms.value(p.idEquipe, "une équipe"));
        if (n < kMinEquipe)
            alerte += QString("%1⚠ Il faudra encore %2 membre(s) pour atteindre le minimum de %3.").arg(alerte.isEmpty() ? "" : "\n").arg(kMinEquipe - n).arg(kMinEquipe);
        if (alerte.isEmpty()) { alerte = "✔ Composition valide."; style = "color: #166534; font-size: 12px;"; }
        aAlerte->setStyleSheet(style);
        aAlerte->setText(alerte);
    };

    remplirParticipants();
    remplirEquipes();
    majApercu();
    QObject::connect(recherche, &QLineEdit::textChanged, dlg, [&](const QString &) { remplirParticipants(); remplirEquipes(); majApercu(); });
    QObject::connect(cbFiltre, QOverload<int>::of(&QComboBox::currentIndexChanged), dlg, [&](int) { remplirParticipants(); remplirEquipes(); majApercu(); });
    QObject::connect(cbPart, QOverload<int>::of(&QComboBox::currentIndexChanged), dlg, [&](int) { remplirEquipes(); majApercu(); });
    QObject::connect(cbEq, QOverload<int>::of(&QComboBox::currentIndexChanged), dlg, [&](int) { majApercu(); });
    QObject::connect(btnAnnuler, &QPushButton::clicked, dlg, &QDialog::reject);

    bool reussi = false;
    QObject::connect(btnOk, &QPushButton::clicked, dlg, [&]() {
        const InfoParticipant p = infoParId(cbPart->currentData().toString());
        if (p.id.isEmpty()) return;
        int idEq = cbEq->currentData().toInt();
        const bool nouvelle = idEq <= 0;
        if (nouvelle) idEq = Participant::prochainIdEquipe();
        if (!Participant::affecterEquipe(p.id, idEq)) {
            QMessageBox::critical(dlg, "Erreur", "L'affectation a échoué.");
            return;
        }
        reussi = true;
        dlg->accept();
    });
    dlg->exec();
    return reussi;
}

// Fenêtre « liste » ouverte quand on clique sur une carte chiffrée (À risque, Nouveaux, Participants actifs...)
void afficherListeParticipants(QWidget *parent, const QString &titre, const QString &sousTitre, const QList<InfoParticipant> &liste)
{
    Fenetre fen = creerFenetre(parent, titre, sousTitre, 860, 520);
    QDialog *dlg = fen.dlg.get();
    const QMap<int, QString> nomsEq = nomsEquipesExistantes(Participant::lister());

    QTableWidget *t = new QTableWidget(0, 6);
    t->setHorizontalHeaderLabels({"Participant", "E-mail", "Compétence", "Statut", "Équipe", "Engagement"});
    configurerTable(t);
    for (int c = 0; c < 5; ++c) t->horizontalHeader()->setSectionResizeMode(c, QHeaderView::ResizeToContents);
    t->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    t->horizontalHeader()->setSectionResizeMode(5, QHeaderView::ResizeToContents);
    for (const InfoParticipant &p : liste) {
        const int r = t->rowCount();
        t->insertRow(r);
        const Metier::Engagement e = Metier::calculerEngagement(p);
        t->setItem(r, 0, cellule(p.nomComplet()));
        t->setItem(r, 1, cellule(p.email));
        t->setItem(r, 2, cellule(nomCompetenceAffiche(p)));
        t->setItem(r, 3, cellule(Metier::libelleStatut(p.statut), Qt::AlignCenter));
        t->setItem(r, 4, cellule(p.aEquipe() ? nomsEq.value(p.idEquipe, "Équipe") : QString("—")));
        QTableWidgetItem *sc = cellule(QString("%1 · %2").arg(e.score).arg(e.categorie), Qt::AlignCenter);
        sc->setForeground(QColor(e.couleurTexte));
        t->setItem(r, 5, sc);
    }
    if (liste.isEmpty()) {
        QLabel *vide = new QLabel("Aucun participant dans cette catégorie pour le moment.");
        vide->setAlignment(Qt::AlignCenter);
        vide->setStyleSheet("color: #64748b; font-size: 13px; padding: 30px;");
        fen.corps->addWidget(vide, 1);
    } else {
        fen.corps->addWidget(t, 1);
    }
    QPushButton *fermer = bouton("Fermer", true);
    QHBoxLayout *bas = new QHBoxLayout();
    bas->addWidget(new QLabel(QString("<span style='color:#64748b'>%1 participant(s)</span>").arg(liste.size())));
    bas->addStretch();
    bas->addWidget(fermer);
    fen.corps->addLayout(bas);
    QObject::connect(fermer, &QPushButton::clicked, dlg, &QDialog::accept);
    dlg->exec();
}

// ============================================================================
//  TABLEAU DES ÉQUIPES : une colonne par équipe, les participants sont des « pastilles » que l'on glisse
//  d'une équipe à l'autre (ou clic droit → Déplacer vers...). Idée originale : on voit et on règle tout au même endroit.
// ============================================================================
const char *kMimeParticipant = "application/x-hacktime-participant";

class Pastille : public QFrame {
public:
    Pastille(const InfoParticipant &p, const QColor &couleur, std::function<void(const QPoint &)> menu, std::function<void()> retirer = nullptr, QWidget *parent = nullptr)
        : QFrame(parent), m_id(p.id), m_menu(std::move(menu))
    {
        setObjectName("pastille");
        setCursor(Qt::OpenHandCursor);
        setStyleSheet(QString("QFrame#pastille { background: #ffffff; border: 1px solid #e2e8f0; border-left: 4px solid %1; border-radius: 9px; }"
                              "QFrame#pastille:hover { border-color: %1; background: #f8fafc; }").arg(couleur.name()));
        QVBoxLayout *l = new QVBoxLayout(this);
        l->setContentsMargins(10, 6, 10, 6);
        l->setSpacing(0);
        QLabel *nom = new QLabel(p.nomComplet());
        nom->setStyleSheet("font-weight: bold; color: #0f172a; font-size: 12px; background: transparent;");
        QLabel *det = new QLabel(QString("%1  ·  %2").arg(nomCompetenceAffiche(p), Metier::libelleStatut(p.statut)));
        det->setStyleSheet("color: #64748b; font-size: 11px; background: transparent;");
        for (QLabel *x : {nom, det}) x->setAttribute(Qt::WA_TransparentForMouseEvents);
        QHBoxLayout *haut = new QHBoxLayout();
        haut->setContentsMargins(0, 0, 0, 0);
        haut->addWidget(nom, 1);
        if (retirer) {
            QToolButton *x = new QToolButton();
            x->setText("✕");
            x->setToolTip("Retirer de l'équipe");
            x->setCursor(Qt::PointingHandCursor);
            x->setStyleSheet("QToolButton { border: none; background: transparent; color: #94a3b8; font-size: 12px; font-weight: bold; padding: 0 3px; }"
                             "QToolButton:hover { color: #dc2626; background: #fee2e2; border-radius: 4px; }");
            QObject::connect(x, &QToolButton::clicked, this, [retirer]() { retirer(); });
            haut->addWidget(x);
        }
        l->addLayout(haut);
        l->addWidget(det);
        m_texte = (p.nom + " " + p.prenom + " " + p.prenom + " " + p.nom + " " + p.email + " " + p.telephone + " " + nomCompetenceAffiche(p)).toLower();
        Fx::soulever(this, couleur, 2, 14, 3);
    }
    bool correspond(const QStringList &mots) const {
        for (const QString &m : mots) if (!m_texte.contains(m)) return false;
        return true;
    }
protected:
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button() == Qt::LeftButton) m_debut = e->position().toPoint();
        QFrame::mousePressEvent(e);
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if (!(e->buttons() & Qt::LeftButton)) return;
        if ((e->position().toPoint() - m_debut).manhattanLength() < QApplication::startDragDistance()) return;
        QDrag *drag = new QDrag(this);
        QMimeData *mime = new QMimeData();
        mime->setData(kMimeParticipant, m_id.toUtf8());
        drag->setMimeData(mime);
        QPixmap pm = grab();
        drag->setPixmap(pm);
        drag->setHotSpot(e->position().toPoint());
        setCursor(Qt::ClosedHandCursor);
        drag->exec(Qt::MoveAction);
        setCursor(Qt::OpenHandCursor);
    }
    void contextMenuEvent(QContextMenuEvent *e) override { if (m_menu) m_menu(e->globalPos()); }
private:
    QString m_id, m_texte;
    QPoint m_debut;
    std::function<void(const QPoint &)> m_menu;
};

class ColonneEquipe : public QFrame {
public:
    ColonneEquipe(int cible, const QColor &couleur, std::function<void(const QString &, int)> depot, QWidget *parent = nullptr)
        : QFrame(parent), m_cible(cible), m_couleur(couleur), m_depot(std::move(depot))
    {
        setObjectName("colonne");
        setAcceptDrops(true);
        setMinimumWidth(235);
        setMaximumWidth(260);
        style(false);
    }
protected:
    void dragEnterEvent(QDragEnterEvent *e) override { if (e->mimeData()->hasFormat(kMimeParticipant)) { e->acceptProposedAction(); style(true); } }
    void dragLeaveEvent(QDragLeaveEvent *) override { style(false); }
    void dropEvent(QDropEvent *e) override {
        style(false);
        if (!e->mimeData()->hasFormat(kMimeParticipant)) return;
        const QString id = QString::fromUtf8(e->mimeData()->data(kMimeParticipant));
        e->acceptProposedAction();
        auto depot = m_depot; const int cible = m_cible;
        QTimer::singleShot(0, [depot, id, cible]() { depot(id, cible); });      // on reconstruit le tableau après la fin du glisser
    }
private:
    void style(bool survol) {
        const QString bord = survol ? m_couleur.name() : (m_cible == -1 ? "#94a3b8" : "#e2e8f0");
        setStyleSheet(QString("QFrame#colonne { background: %1; border: %2 %3; border-top: 5px solid %4; border-radius: 12px; }")
                          .arg(survol ? "#eff6ff" : "#f8fafc", survol ? "2px solid" : (m_cible == -1 ? "1px dashed" : "1px solid"), bord, m_couleur.name()));
    }
    int m_cible;
    QColor m_couleur;
    std::function<void(const QString &, int)> m_depot;
};

struct Annulation { QString id; int de; int vers; QString statut; int groupe; };

// Message proposé automatiquement selon l'état de l'équipe : complète (4 à 6) ou pas encore complète
void messageEquipe(const QString &nom, const QList<InfoParticipant> &membres, QString *sujet, QString *corps)
{
    QStringList noms;
    for (const InfoParticipant &m : membres) noms << m.nomComplet();
    QString court = nom;
    if (court.startsWith("Équipe ")) court = court.mid(7);
    const int n = membres.size();
    if (n >= kMinEquipe) {
        *sujet = "HackTime - equipe complete";
        *corps = QString("Bonjour,\nBonne nouvelle : votre equipe %1 est complete (%2/%3 membres) !\nMembres : %4.\nPrenez contact entre vous.\nHackTime")
                     .arg(court).arg(n).arg(kMaxEquipe).arg(noms.join(", "));
    } else {
        *sujet = "HackTime - equipe a completer";
        *corps = QString("Bonjour,\nVotre equipe %1 n'est pas encore complete : %2 membre(s), minimum %3 (il en manque %4).\nMembres : %5.\nD'autres participants vont etre affectes bientot.\nHackTime")
                     .arg(court).arg(n).arg(kMinEquipe).arg(kMinEquipe - n).arg(noms.join(", "));
    }
}

// Carte d'équipe (image à imprimer ou partager) : nom, sièges, état, membres et QR code
QImage carteEquipeImage(const QString &nom, const QList<InfoParticipant> &membres, const QImage &qr)
{
    const int L = 980, H = 560;
    QImage img(L, H, QImage::Format_RGB32);
    img.fill(QColor("#f8fafc"));
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    QLinearGradient g(0, 0, L, 0);
    g.setColorAt(0, QColor("#0d1b2a"));
    g.setColorAt(1, QColor("#1d3f72"));
    p.fillRect(0, 0, L, 120, g);
    p.fillRect(0, 120, L, 5, QColor("#f26b0f"));
    p.setPen(Qt::white);
    p.setFont(QFont("Arial", 28, QFont::Bold));
    p.drawText(QRect(34, 18, L - 300, 54), Qt::AlignLeft | Qt::AlignVCenter, nom);
    p.setFont(QFont("Arial", 12));
    p.setPen(QColor("#cbd5e1"));
    p.drawText(QRect(34, 72, L - 300, 30), Qt::AlignLeft | Qt::AlignVCenter, "HackTime · Carte d'équipe");
    const bool complete = membres.size() >= kMinEquipe;
    const QString etat = complete ? "✔ ÉQUIPE COMPLÈTE" : QString("⚠ INCOMPLÈTE : il manque %1").arg(kMinEquipe - membres.size());
    p.setBrush(complete ? QColor("#16a34a") : QColor("#f26b0f"));
    p.setPen(Qt::NoPen);
    p.drawRoundedRect(QRectF(L - 290, 38, 256, 44), 22, 22);
    p.setPen(Qt::white);
    p.setFont(QFont("Arial", 12, QFont::Bold));
    p.drawText(QRectF(L - 290, 38, 256, 44), Qt::AlignCenter, etat);
    // sièges
    const QColor coul = Fx::couleurCompetence(competenceDominante(membres));
    for (int i = 0; i < kMaxEquipe; ++i) {
        const QRectF r(34 + i * 44, 150, 34, 34);
        if (i < membres.size()) { p.setPen(Qt::NoPen); p.setBrush(coul); }
        else { p.setBrush(Qt::NoBrush); p.setPen(QPen(i < kMinEquipe ? QColor("#fb923c") : QColor("#cbd5e1"), 2.5, i < kMinEquipe ? Qt::DashLine : Qt::SolidLine)); }
        p.drawRoundedRect(r, 10, 10);
    }
    p.setPen(QColor("#0f172a"));
    p.setFont(QFont("Arial", 14, QFont::Bold));
    p.drawText(QRect(310, 148, 300, 38), Qt::AlignLeft | Qt::AlignVCenter, QString("%1 / %2 membres").arg(membres.size()).arg(kMaxEquipe));
    // membres
    int y = 215;
    for (const InfoParticipant &m : membres) {
        const QColor c = Fx::couleurCompetence(nomCompetenceAffiche(m));
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        p.drawRoundedRect(QRectF(34, y, 6, 40), 3, 3);
        p.setPen(QColor("#0f172a"));
        p.setFont(QFont("Arial", 14, QFont::Bold));
        p.drawText(QRect(52, y - 2, 420, 24), Qt::AlignLeft | Qt::AlignVCenter, m.nomComplet());
        p.setPen(QColor("#64748b"));
        p.setFont(QFont("Arial", 11));
        p.drawText(QRect(52, y + 20, 420, 20), Qt::AlignLeft | Qt::AlignVCenter, QString("%1  ·  %2").arg(nomCompetenceAffiche(m), m.email));
        y += 52;
    }
    // QR
    if (!qr.isNull()) {
        const QImage q = qr.scaled(340, 340, Qt::KeepAspectRatio, Qt::FastTransformation);
        p.setBrush(Qt::white);
        p.setPen(QPen(QColor("#e2e8f0"), 2));
        p.drawRoundedRect(QRectF(L - 390, 170, 360, 360), 16, 16);
        p.drawImage(QPointF(L - 380, 180), q);
        p.setPen(QColor("#475569"));
        p.setFont(QFont("Arial", 11));
        p.drawText(QRect(L - 400, 534, 380, 22), Qt::AlignCenter, "Scannez pour écrire à toute l'équipe");
    }
    return img;
}

// QR code d'une équipe : en le scannant, le téléphone ouvre un e-mail déjà adressé à tous les membres, avec un message
// adapté (équipe complète ou non). Le message est modifiable et le QR se met à jour en direct.
void qrEquipe(QWidget *parent, const QString &nom, const QList<InfoParticipant> &membres)
{
    QStringList adresses;
    for (const InfoParticipant &m : membres) if (!m.email.trimmed().isEmpty()) adresses << m.email.trimmed();
    if (adresses.isEmpty()) {
        QMessageBox::information(parent, "QR code", "Aucun membre de cette équipe n'a d'adresse e-mail.");
        return;
    }
    QString sujet0, corps0;
    messageEquipe(nom, membres, &sujet0, &corps0);

    Fenetre fen = creerFenetre(parent, "QR code : " + nom,
        "Scannez-le avec un téléphone : un e-mail adressé à toute l'équipe s'ouvre, message déjà écrit.", 900, 700);
    QDialog *dlg = fen.dlg.get();
    QHBoxLayout *ligne = new QHBoxLayout();
    ligne->setSpacing(18);
    fen.corps->addLayout(ligne, 1);

    QVBoxLayout *gauche = new QVBoxLayout();
    QLabel *image = new QLabel();
    image->setFixedSize(400, 400);
    image->setAlignment(Qt::AlignCenter);
    image->setStyleSheet("background: #ffffff; border: 1px solid #e2e8f0; border-radius: 14px;");
    gauche->addWidget(image);
    QLabel *etat = new QLabel();
    etat->setAlignment(Qt::AlignCenter);
    etat->setWordWrap(true);
    gauche->addWidget(etat);
    gauche->addStretch();
    ligne->addLayout(gauche);

    QVBoxLayout *droite = new QVBoxLayout();
    const bool complete = membres.size() >= kMinEquipe;
    QLabel *badge = new QLabel(complete ? QString("✔ Équipe complète (%1/%2)").arg(membres.size()).arg(kMaxEquipe)
                                        : QString("⚠ Équipe incomplète : %1/%2, il manque %3 membre(s)").arg(membres.size()).arg(kMinEquipe).arg(kMinEquipe - membres.size()));
    badge->setStyleSheet(QString("background: %1; color: %2; border-radius: 10px; padding: 8px 12px; font-weight: bold;")
                             .arg(complete ? "#dcfce7" : "#ffedd5", complete ? "#166534" : "#9a3412"));
    droite->addWidget(badge);
    droite->addWidget(new QLabel("<b>Format du QR code</b> (si votre téléphone n'ouvre pas le mail, essayez un autre)"));
    QComboBox *format = new QComboBox();
    format->addItem("📧 E-mail prêt à envoyer (iPhone et Android)", "mailto");
    format->addItem("📧 E-mail, format Android / Google Lens", "matmsg");
    format->addItem("📝 Afficher le message (texte à lire)", "texte");
    droite->addWidget(format);
    droite->addWidget(new QLabel("<b>Destinataires</b> (tous les membres)"));
    QLabel *dest = new QLabel(adresses.join(",  "));
    dest->setWordWrap(true);
    dest->setStyleSheet("color: #475569; font-size: 11px;");
    droite->addWidget(dest);
    droite->addWidget(new QLabel("<b>Objet</b>"));
    QLineEdit *objet = new QLineEdit(sujet0);
    droite->addWidget(objet);
    droite->addWidget(new QLabel("<b>Message</b> (modifiable : le QR se met à jour)"));
    QTextEdit *texte = new QTextEdit();
    texte->setPlainText(corps0);
    droite->addWidget(texte, 1);
    ligne->addLayout(droite, 1);

    QPushButton *carte = bouton("Enregistrer la carte d'équipe (PNG)", true);
    QPushButton *enreg = bouton("QR seul (PNG)", false);
    QPushButton *copier = bouton("Copier le lien", false);
    QPushButton *fermer = bouton("Fermer", false);
    QHBoxLayout *bas = new QHBoxLayout();
    bas->addWidget(carte);
    bas->addWidget(enreg);
    bas->addWidget(copier);
    bas->addStretch();
    bas->addWidget(fermer);
    fen.corps->addLayout(bas);

    QImage qrCourant;
    QString lienCourant;
    auto maj = [&]() {
        const QString fmt = format->currentData().toString();
        QString lien;
        if (fmt == "matmsg") {
            auto esc = [](QString t) { return t.replace("\\", "\\\\").replace(";", "\\;").replace(":", "\\:").replace(",", "\\,"); };
            lien = "MATMSG:TO:" + adresses.join(",") + ";SUB:" + esc(objet->text()) + ";BODY:" + esc(texte->toPlainText().replace("\n", " ")) + ";;";
        } else if (fmt == "texte") {
            lien = "A : " + adresses.join(", ") + "\nObjet : " + objet->text() + "\n\n" + texte->toPlainText();
        } else {
            lien = "mailto:" + adresses.join(",") + "?subject=" + QString::fromLatin1(QUrl::toPercentEncoding(objet->text()))
                   + "&body=" + QString::fromLatin1(QUrl::toPercentEncoding(texte->toPlainText()));
        }
        const int octets = lien.toUtf8().size();
        QImage base = Qr::image(lien, 1, 4);
        if (base.isNull()) {
            qrCourant = QImage();
            image->setPixmap(QPixmap());
            image->setText("Message trop long");
            etat->setText(QString("<span style='color:#b91c1c'><b>%1 / %2 octets</b> : raccourcissez le message.</span>").arg(octets).arg(Qr::capaciteOctets()));
            carte->setEnabled(false); enreg->setEnabled(false); copier->setEnabled(false);
            return;
        }
        const int modules = base.width();
        qrCourant = Qr::image(lien, std::max(3, 800 / modules), 4);
        lienCourant = lien;
        image->setPixmap(QPixmap::fromImage(qrCourant).scaled(384, 384, Qt::KeepAspectRatio, Qt::FastTransformation));
        etat->setText(QString("<span style='color:#64748b'>%1 / %2 octets · plus le message est court, plus le QR est facile à scanner</span>").arg(octets).arg(Qr::capaciteOctets()));
        carte->setEnabled(true); enreg->setEnabled(true); copier->setEnabled(true);
    };
    maj();
    QObject::connect(format, QOverload<int>::of(&QComboBox::currentIndexChanged), dlg, [&](int) { maj(); });
    QObject::connect(objet, &QLineEdit::textChanged, dlg, [&](const QString &) { maj(); });
    QObject::connect(texte, &QTextEdit::textChanged, dlg, [&]() { maj(); });
    QObject::connect(carte, &QPushButton::clicked, dlg, [&]() {
        const QString f = QFileDialog::getSaveFileName(dlg, "Enregistrer la carte d'équipe", "Carte_" + nom + ".png", "Image PNG (*.png)");
        if (!f.isEmpty()) carteEquipeImage(nom, membres, qrCourant).save(f);
    });
    QObject::connect(enreg, &QPushButton::clicked, dlg, [&]() {
        const QString f = QFileDialog::getSaveFileName(dlg, "Enregistrer le QR code", "QR_" + nom + ".png", "Image PNG (*.png)");
        if (!f.isEmpty()) qrCourant.save(f);
    });
    QObject::connect(copier, &QPushButton::clicked, dlg, [&]() { QApplication::clipboard()->setText(lienCourant); });
    QObject::connect(fermer, &QPushButton::clicked, dlg, &QDialog::accept);
    dlg->exec();
}

// Choix des participants à ajouter à une équipe (recherche + sélection multiple)
QList<InfoParticipant> choisirPourEquipe(QWidget *parent, int idEquipe, const QString &nomEquipe, int placesLibres)
{
    const QList<InfoParticipant> tous = Participant::lister();
    const QMap<int, QString> noms = nomsEquipesExistantes(tous);
    Fenetre fen = creerFenetre(parent, "Ajouter à " + nomEquipe,
                               QString("Sélectionnez un ou plusieurs participants (il reste %1 place(s)).").arg(placesLibres), 600, 520);
    QDialog *dlg = fen.dlg.get();
    QLineEdit *rech = new QLineEdit();
    rech->setPlaceholderText("🔍  Rechercher : nom, prénom, e-mail, compétence...");
    rech->setClearButtonEnabled(true);
    fen.corps->addWidget(rech);
    QListWidget *liste = new QListWidget();
    liste->setSelectionMode(QAbstractItemView::ExtendedSelection);
    fen.corps->addWidget(liste, 1);
    QList<InfoParticipant> candidats;
    for (const InfoParticipant &p : tous)
        if (p.statut != "INACTIF" && p.idEquipe != idEquipe) candidats << p;
    std::stable_sort(candidats.begin(), candidats.end(), [](const InfoParticipant &a, const InfoParticipant &b) { return !a.aEquipe() && b.aEquipe(); });
    auto remplir = [&]() {
        liste->clear();
        const QStringList mots = rech->text().trimmed().toLower().split(' ', Qt::SkipEmptyParts);
        for (int i = 0; i < candidats.size(); ++i) {
            const InfoParticipant &p = candidats[i];
            const QString foin = (p.nom + " " + p.prenom + " " + p.prenom + " " + p.nom + " " + p.email + " " + p.telephone + " " + nomCompetenceAffiche(p)).toLower();
            bool ok = true;
            for (const QString &m : mots) if (!foin.contains(m)) { ok = false; break; }
            if (!ok) continue;
            QListWidgetItem *it = new QListWidgetItem(QString("%1   ·   %2   ·   %3").arg(p.nomComplet(), nomCompetenceAffiche(p),
                p.aEquipe() ? QString("🔵 dans %1").arg(noms.value(p.idEquipe, "une équipe")) : QString("🟢 sans équipe")));
            it->setData(Qt::UserRole, i);
            liste->addItem(it);
        }
    };
    remplir();
    QObject::connect(rech, &QLineEdit::textChanged, dlg, [&](const QString &) { remplir(); });
    QPushButton *ok = bouton("Ajouter", true), *annuler = bouton("Annuler", false);
    QHBoxLayout *bas = new QHBoxLayout();
    bas->addStretch();
    bas->addWidget(annuler);
    bas->addWidget(ok);
    fen.corps->addLayout(bas);
    QList<InfoParticipant> choisis;
    QObject::connect(annuler, &QPushButton::clicked, dlg, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, dlg, [&]() {
        if (liste->selectedItems().size() > placesLibres) {
            QMessageBox::warning(dlg, "Trop de participants", QString("Il ne reste que %1 place(s) dans cette équipe.").arg(placesLibres));
            return;
        }
        for (QListWidgetItem *it : liste->selectedItems()) choisis << candidats[it->data(Qt::UserRole).toInt()];
        dlg->accept();
    });
    QObject::connect(liste, &QListWidget::itemDoubleClicked, ok, &QPushButton::click);
    dlg->exec();
    return choisis;
}

void historiqueDesDeplacements(QWidget *parent)
{
    Fenetre fen = creerFenetre(parent, "Historique des déplacements", "Les derniers mouvements de participants entre équipes (enregistrés dans la base).", 760, 480);
    QDialog *dlg = fen.dlg.get();
    const QList<InfoParticipant> tous = Participant::lister();
    const QMap<int, QString> noms = nomsEquipesExistantes(tous);
    QMap<QString, QString> parId;
    for (const InfoParticipant &p : tous) parId[p.id] = p.nomComplet();
    auto equipe = [&](int id) { return id <= 0 ? QString("Sans équipe") : noms.value(id, "Équipe dissoute"); };
    const QList<DeplacementHisto> h = Participant::historiqueDeplacements(60);
    QTableWidget *t = new QTableWidget(0, 4);
    t->setHorizontalHeaderLabels({"Date", "Participant", "Depuis", "Vers"});
    configurerTable(t);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    for (const DeplacementHisto &d : h) {
        const int r = t->rowCount();
        t->insertRow(r);
        t->setItem(r, 0, cellule(d.date.toString("dd/MM/yyyy HH:mm")));
        t->setItem(r, 1, cellule(parId.value(d.idParticipant, "Participant #" + d.idParticipant)));
        t->setItem(r, 2, cellule(equipe(d.de)));
        t->setItem(r, 3, cellule(equipe(d.vers)));
    }
    if (h.isEmpty()) {
        QLabel *vide = new QLabel("Aucun déplacement enregistré pour l'instant.");
        vide->setAlignment(Qt::AlignCenter);
        vide->setStyleSheet("color: #64748b; padding: 30px;");
        fen.corps->addWidget(vide, 1);
    } else {
        fen.corps->addWidget(t, 1);
    }
    QPushButton *fermer = bouton("Fermer", true);
    QHBoxLayout *bas = new QHBoxLayout();
    bas->addStretch();
    bas->addWidget(fermer);
    fen.corps->addLayout(bas);
    QObject::connect(fermer, &QPushButton::clicked, dlg, &QDialog::accept);
    dlg->exec();
}

bool tableauEquipes(QWidget *parent)
{
    bool modifie = false;
    QList<Annulation> pile;
    int compteurGroupe = 0;
    Fenetre fen = creerFenetre(parent, "Tableau des équipes",
        "Glissez un participant d'une équipe à l'autre, ou utilisez les boutons de chaque équipe. Une équipe : 4 à 6 membres.", 1180, 700);
    QDialog *dlg = fen.dlg.get();
    QVBoxLayout *corps = fen.corps;

    QHBoxLayout *kpis = new QHBoxLayout();
    kpis->setSpacing(10);
    corps->addLayout(kpis);

    QHBoxLayout *barre = new QHBoxLayout();
    QLineEdit *recherche = new QLineEdit();
    recherche->setPlaceholderText("🔍  Trouver un participant : nom, prénom, e-mail, compétence...");
    recherche->setClearButtonEnabled(true);
    QPushButton *btnAnnuler = bouton("↩  Annuler le dernier déplacement", false);
    QPushButton *btnHisto = bouton("🕘  Historique", false);
    barre->addWidget(recherche, 1);
    barre->addWidget(btnAnnuler);
    barre->addWidget(btnHisto);
    corps->addLayout(barre);

    QScrollArea *scroll = new QScrollArea();
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setStyleSheet("QScrollArea { background: transparent; } QScrollArea > QWidget > QWidget { background: transparent; }");
    corps->addWidget(scroll, 1);

    QPushButton *fermer = bouton("Fermer", true);
    QHBoxLayout *bas = new QHBoxLayout();
    QLabel *aide = new QLabel("💡 ＋ ajoute des participants · QR = e-mail à toute l'équipe · 🗑 dissout l'équipe · ✕ retire un participant · clic droit = Déplacer vers...");
    aide->setStyleSheet("color: #64748b; font-size: 11px;");
    bas->addWidget(aide);
    bas->addStretch();
    bas->addWidget(fermer);
    corps->addLayout(bas);
    QObject::connect(fermer, &QPushButton::clicked, dlg, &QDialog::accept);

    std::function<void()> reconstruire;
    std::function<bool(const QString &, int, int)> deplacer;      // id, cible, groupe d'annulation (0 = nouveau groupe)

    reconstruire = [&]() {
        const QList<InfoParticipant> tous = Participant::lister();
        QMap<int, QList<InfoParticipant>> equipes;
        QList<InfoParticipant> libres;
        for (const InfoParticipant &p : tous) {
            if (p.statut == "INACTIF") continue;
            if (p.aEquipe()) equipes[p.idEquipe].append(p); else libres.append(p);
        }
        const QMap<int, QString> noms = nomsEquipesExistantes(tous);
        btnAnnuler->setEnabled(!pile.isEmpty());

        viderLayout(kpis);
        int completes = 0, incompletes = 0;
        for (auto it = equipes.constBegin(); it != equipes.constEnd(); ++it) (it.value().size() >= kMinEquipe ? completes : incompletes)++;
        kpis->addWidget(carteKpi("Équipes", QString::number(equipes.size()), "#0d1b2a"));
        kpis->addWidget(carteKpi("Complètes (4 à 6)", QString::number(completes), "#16a34a"));
        kpis->addWidget(carteKpi("Incomplètes (< 4)", QString::number(incompletes), "#ea580c"));
        kpis->addWidget(carteKpi("Sans équipe", QString::number(libres.size()), "#2563eb"));

        QWidget *plateau = new QWidget();
        QHBoxLayout *ligne = new QHBoxLayout(plateau);
        ligne->setContentsMargins(2, 6, 2, 6);
        ligne->setSpacing(12);

        const QStringList mots = recherche->text().trimmed().toLower().split(' ', Qt::SkipEmptyParts);

        auto outil = [&](const QString &texte, const QString &tip) {
            QToolButton *b = new QToolButton();
            b->setText(texte);
            b->setToolTip(tip);
            b->setCursor(Qt::PointingHandCursor);
            b->setStyleSheet("QToolButton { background: #ffffff; border: 1px solid #cbd5e1; border-radius: 6px; padding: 2px 7px; font-size: 11px; font-weight: bold; color: #334155; }"
                             "QToolButton:hover { background: #eff6ff; border-color: #2563eb; color: #1d4ed8; }");
            return b;
        };

        auto colonne = [&](int cible, const QString &titre, const QString &sousTitre, const QColor &coul,
                           const QList<InfoParticipant> &membres, bool avecSieges) {
            ColonneEquipe *col = new ColonneEquipe(cible, coul, [&](const QString &id, int c) { deplacer(id, c, 0); });
            QVBoxLayout *cl = new QVBoxLayout(col);
            cl->setContentsMargins(10, 10, 10, 10);
            cl->setSpacing(7);
            QHBoxLayout *entete = new QHBoxLayout();
            QLabel *t = new QLabel(titre);
            t->setWordWrap(true);
            t->setStyleSheet("font-size: 13px; font-weight: bold; color: #0d1b2a; background: transparent;");
            entete->addWidget(t, 1);
            if (cible > 0) {
                QToolButton *bAjout = outil("＋", "Ajouter des participants à cette équipe");
                QToolButton *bQr = outil("QR", "QR code : e-mail à toute l'équipe");
                QToolButton *bDis = outil("🗑", "Dissoudre l'équipe (les membres deviennent « sans équipe »)");
                entete->addWidget(bAjout);
                entete->addWidget(bQr);
                entete->addWidget(bDis);
                const QString nomEq = titre;
                const QList<InfoParticipant> ms = membres;
                QObject::connect(bAjout, &QToolButton::clicked, dlg, [&, cible, nomEq, ms]() {
                    const int libre = kMaxEquipe - ms.size();
                    if (libre <= 0) { QMessageBox::warning(dlg, "Équipe complète", QString("%1 a déjà %2 membres.").arg(nomEq).arg(kMaxEquipe)); return; }
                    const QList<InfoParticipant> choisis = choisirPourEquipe(dlg, cible, nomEq, libre);
                    if (choisis.isEmpty()) return;
                    const int g = ++compteurGroupe;
                    QTimer::singleShot(0, dlg, [&, choisis, cible, g]() { for (const InfoParticipant &p : choisis) deplacer(p.id, cible, g); });
                });
                QObject::connect(bQr, &QToolButton::clicked, dlg, [dlg, nomEq, ms]() { qrEquipe(dlg, nomEq, ms); });
                QObject::connect(bDis, &QToolButton::clicked, dlg, [&, nomEq, ms]() {
                    if (QMessageBox::question(dlg, "Dissoudre l'équipe",
                            QString("Dissoudre « %1 » ?\n%2 participant(s) deviendront « sans équipe ».").arg(nomEq).arg(ms.size())) != QMessageBox::Yes) return;
                    const int g = ++compteurGroupe;
                    QTimer::singleShot(0, dlg, [&, ms, g]() { for (const InfoParticipant &p : ms) deplacer(p.id, 0, g); });
                });
            }
            cl->addLayout(entete);
            if (!sousTitre.isEmpty()) {
                QLabel *st = new QLabel(sousTitre);
                st->setStyleSheet("font-size: 11px; color: #64748b; background: transparent;");
                cl->addWidget(st);
            }
            if (avecSieges) cl->addWidget(new Fx::Sieges(membres.size(), kMaxEquipe, kMinEquipe, coul));
            for (const InfoParticipant &p : membres) {
                const InfoParticipant copie = p;
                std::function<void()> retirer;
                if (cible > 0) retirer = [&, copie]() { QTimer::singleShot(0, dlg, [&, copie]() { deplacer(copie.id, 0, 0); }); };
                Pastille *pa = new Pastille(p, Fx::couleurCompetence(nomCompetenceAffiche(p)), [&, copie](const QPoint &pos) {
                    QMenu menu;
                    QMenu *sous = menu.addMenu("Déplacer vers");
                    for (auto it = equipes.constBegin(); it != equipes.constEnd(); ++it) {
                        if (it.key() == copie.idEquipe) continue;
                        QAction *a = sous->addAction(QString("%1  (%2/%3)").arg(noms.value(it.key()), QString::number(it.value().size()), QString::number(kMaxEquipe)));
                        a->setEnabled(it.value().size() < kMaxEquipe);
                        const int id = it.key();
                        QObject::connect(a, &QAction::triggered, dlg, [&, id, copie]() { deplacer(copie.id, id, 0); });
                    }
                    sous->addSeparator();
                    QAction *n = sous->addAction("➕  Nouvelle équipe");
                    QObject::connect(n, &QAction::triggered, dlg, [&, copie]() { deplacer(copie.id, -1, 0); });
                    if (copie.aEquipe()) {
                        QAction *r = menu.addAction("Retirer de l'équipe (sans équipe)");
                        QObject::connect(r, &QAction::triggered, dlg, [&, copie]() { deplacer(copie.id, 0, 0); });
                    }
                    menu.exec(pos);
                }, retirer);
                pa->setVisible(mots.isEmpty() || pa->correspond(mots));
                cl->addWidget(pa);
            }
            if (membres.isEmpty()) {
                QLabel *vide = new QLabel(cible == -1 ? "Déposez ici un participant pour créer une équipe." : "Aucun participant");
                vide->setWordWrap(true);
                vide->setAlignment(Qt::AlignCenter);
                vide->setStyleSheet("color: #94a3b8; font-size: 11px; padding: 18px 4px; background: transparent;");
                cl->addWidget(vide);
            }
            cl->addStretch();
            ligne->addWidget(col);
        };

        colonne(0, "Sans équipe", QString("%1 participant(s) à placer").arg(libres.size()), QColor("#2563eb"), libres, false);
        for (auto it = equipes.constBegin(); it != equipes.constEnd(); ++it) {
            const QList<InfoParticipant> &ms = it.value();
            const QString etat = ms.size() >= kMinEquipe ? QString("✔ Complète") : QString("⚠ Incomplète : encore %1").arg(kMinEquipe - ms.size());
            colonne(it.key(), noms.value(it.key()), QString("%1 / %2  ·  %3").arg(ms.size()).arg(kMaxEquipe).arg(etat),
                    Fx::couleurCompetence(competenceDominante(ms)), ms, true);
        }
        colonne(-1, "➕  Nouvelle équipe", "Déposez un participant ici", QColor("#94a3b8"), {}, false);
        ligne->addStretch();
        scroll->setWidget(plateau);
    };

    deplacer = [&](const QString &id, int cible, int groupe) -> bool {
        const QList<InfoParticipant> tous = Participant::lister();
        InfoParticipant p;
        for (const InfoParticipant &x : tous) if (x.id == id) p = x;
        if (p.id.isEmpty() || (cible > 0 && p.idEquipe == cible) || (cible == 0 && !p.aEquipe())) return false;
        const QMap<int, QString> noms = nomsEquipesExistantes(tous);
        if (cible > 0) {
            QList<InfoParticipant> membres;
            for (const InfoParticipant &x : tous) if (x.idEquipe == cible && x.statut != "INACTIF") membres << x;
            if (membres.size() >= kMaxEquipe) {
                QMessageBox::warning(dlg, "Équipe complète", QString("%1 a déjà %2 membres (maximum).").arg(noms.value(cible)).arg(kMaxEquipe));
                return false;
            }
            const QString dom = competenceDominante(membres), lib = nomCompetenceAffiche(p);
            if (dom != "Mixte" && !p.competence.isEmpty() && dom != lib) {
                if (QMessageBox::question(dlg, "Compétence différente",
                        QString("%1 est en « %2 » alors que %3 est une équipe « %4 ».\nDéplacer quand même ?").arg(p.nomComplet(), lib, noms.value(cible), dom)) != QMessageBox::Yes)
                    return false;
            }
        }
        const int vers = cible > 0 ? cible : (cible == 0 ? 0 : Participant::prochainIdEquipe());
        const bool ok = (cible == 0) ? Participant::retirerDeEquipe(p.id) : Participant::affecterEquipe(p.id, vers);
        if (!ok) { QMessageBox::critical(dlg, "Erreur", "Le déplacement a échoué."); return false; }
        Participant::journaliserDeplacement(p.id, p.idEquipe, vers, p.statut);
        pile.append({p.id, p.idEquipe, vers, p.statut, groupe > 0 ? groupe : ++compteurGroupe});
        modifie = true;
        reconstruire();
        return true;
    };

    QObject::connect(btnAnnuler, &QPushButton::clicked, dlg, [&]() {
        if (pile.isEmpty()) return;
        const int g = pile.last().groupe;
        while (!pile.isEmpty() && pile.last().groupe == g) {
            const Annulation a = pile.takeLast();
            if (a.de > 0) Participant::affecterEquipe(a.id, a.de); else Participant::retirerDeEquipe(a.id);
            Participant::changerStatut(a.id, a.statut);
            Participant::journaliserDeplacement(a.id, a.vers, a.de, a.statut);
        }
        modifie = true;
        reconstruire();
    });
    QObject::connect(btnHisto, &QPushButton::clicked, dlg, [&]() { historiqueDesDeplacements(dlg); });
    QObject::connect(recherche, &QLineEdit::textChanged, dlg, [&](const QString &) { reconstruire(); });
    reconstruire();
    dlg->resize(1180, 700);
    dlg->exec();
    return modifie;
}

// ============================================================================
//  MÉTIER 2 : engagement, participants à risque, relances, escalade
// ============================================================================
bool relances(QWidget *parent)
{
    bool modifie = false;
    Fenetre fen = creerFenetre(parent, "Engagement des participants",
        "Score /100 = profil (20) + équipe (25) + statut (25) + réactivité (20) + relances (10).  "
        "Actif ≥ 70  ·  À surveiller 40-69  ·  À risque < 40.  Après 2 relances sans réponse : escalade possible.", 1000, 640);
    QDialog *dlg = fen.dlg.get();
    QVBoxLayout *corps = fen.corps;

    QHBoxLayout *kpis = new QHBoxLayout();
    kpis->setSpacing(10);
    corps->addLayout(kpis);

    QTableWidget *table = new QTableWidget(0, 6);
    table->setHorizontalHeaderLabels({"Participant", "E-mail", "Score", "Catégorie", "Relances", "Motif"});
    configurerTable(table);
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Stretch);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    corps->addWidget(table, 1);

    QLabel *aide = new QLabel("Les participants à risque sont présélectionnés. Utilisez Ctrl / Maj pour modifier la sélection.");
    aide->setStyleSheet("color: #64748b; font-size: 11px;");
    corps->addWidget(aide);

    QHBoxLayout *boutons = new QHBoxLayout();
    QPushButton *btnRelance = bouton("✉  Envoyer un e-mail (relance, rappel...)", true);
    QPushButton *btnEscalade = bouton("Escalade : marquer Inactif", false);
    QPushButton *btnFermer = bouton("Fermer", false);
    boutons->addWidget(btnRelance);
    boutons->addWidget(btnEscalade);
    boutons->addStretch();
    boutons->addWidget(btnFermer);
    corps->addLayout(boutons);

    QList<InfoParticipant> affiches;

    auto remplir = [&]() {
        affiches.clear();
        table->setRowCount(0);
        viderLayout(kpis);
        int nbRisque = 0, nbSurveiller = 0, nbNouveau = 0, nbEscalade = 0;
        QList<InfoParticipant> lRisque, lSurveiller, lNouveau, lEscalade;

        struct Ligne { InfoParticipant p; Metier::Engagement e; };
        QList<Ligne> lignes;
        for (const InfoParticipant &p : Participant::lister()) {
            const Metier::Engagement e = Metier::calculerEngagement(p);
            if (e.categorie == "Inactif") continue;
            if (e.categorie == "Nouveau") { nbNouveau++; lNouveau << p; continue; }
            if (e.categorie == "À risque") { nbRisque++; lRisque << p; lignes.append({p, e}); }
            else if (e.categorie == "À surveiller") { nbSurveiller++; lSurveiller << p; lignes.append({p, e}); }
            if (e.categorie != "Actif" && p.nbRelances >= 2) { nbEscalade++; lEscalade << p; }
        }
        std::sort(lignes.begin(), lignes.end(), [](const Ligne &a, const Ligne &b) { return a.e.score < b.e.score; });

        for (const Ligne &l : lignes) {
            const int r = table->rowCount();
            table->insertRow(r);
            affiches.append(l.p);
            table->setItem(r, 0, cellule(l.p.nomComplet()));
            table->setItem(r, 1, cellule(l.p.email));
            table->setItem(r, 2, cellule(QString::number(l.e.score), Qt::AlignCenter));
            QTableWidgetItem *cat = cellule(l.e.categorie, Qt::AlignCenter);
            cat->setForeground(QColor(l.e.couleurTexte));
            QFont f = cat->font(); f.setBold(true); cat->setFont(f);
            table->setItem(r, 3, cat);
            table->setItem(r, 4, cellule(QString::number(l.p.nbRelances), Qt::AlignCenter));
            table->setItem(r, 5, cellule(Metier::motifRisque(l.p)));
            if (l.e.categorie == "À risque")
                table->selectionModel()->select(table->model()->index(r, 0),
                                                QItemSelectionModel::Select | QItemSelectionModel::Rows);
        }
        auto kpiListe = [&](const QString &titre, const QString &couleur, const QList<InfoParticipant> &l, const QString &detail) {
            QFrame *k = carteKpi(titre, QString::number(l.size()), couleur);
            kpis->addWidget(k);
            Fx::cliquable(k, [=]() { afficherListeParticipants(dlg, titre, detail, l); }, "Cliquer pour voir la liste");
        };
        kpiListe("À risque", "#dc2626", lRisque, "Score d'engagement < 40");
        kpiListe("À surveiller", "#ea580c", lSurveiller, "Score d'engagement entre 40 et 69");
        kpiListe("Nouveaux (période de grâce)", "#2563eb", lNouveau, "Inscrits récemment : pas encore relancés");
        kpiListe("Escalade possible", "#0d1b2a", lEscalade, "Au moins 2 relances sans réponse");
    };
    remplir();

    auto selection = [&]() {
        QList<InfoParticipant> sel;
        QSet<int> lignes;
        for (const QModelIndex &i : table->selectionModel()->selectedRows())
            lignes.insert(i.row());
        for (int r : lignes) sel.append(affiches[r]);
        return sel;
    };

    QObject::connect(btnRelance, &QPushButton::clicked, dlg, [&]() {
        QStringList ids;
        for (const InfoParticipant &p : selection()) ids << p.id;
        if (envoyerEmailsParticipants(dlg, ids, "relance")) {      // fenêtre d'e-mails (relance, rappel, félicitations...)
            modifie = true;
            remplir();
        }
    });

    QObject::connect(btnEscalade, &QPushButton::clicked, dlg, [&]() {
        QList<InfoParticipant> eligibles;
        for (const InfoParticipant &p : selection())
            if (p.nbRelances >= 2) eligibles.append(p);
        if (eligibles.isEmpty()) {
            QMessageBox::information(dlg, "Escalade", selection().isEmpty()
                ? "Sélectionnez d'abord un ou plusieurs participants dans le tableau (Ctrl / Maj pour en choisir plusieurs)."
                : "Aucun des participants sélectionnés n'a atteint 2 relances sans réponse.");
            return;
        }
        QStringList noms;
        for (const InfoParticipant &p : eligibles) noms << p.nomComplet();
        const auto rep = QMessageBox::question(dlg, "Escalade",
            QString("Marquer %1 participant(s) comme Inactif(s) ?\n\n%2\n\nLeur place pourra être proposée à la liste d'attente.")
                .arg(eligibles.size()).arg(noms.join("\n")));
        if (rep != QMessageBox::Yes) return;
        for (const InfoParticipant &p : eligibles)
            Participant::changerStatut(p.id, "INACTIF");
        modifie = true;
        remplir();
    });

    QObject::connect(btnFermer, &QPushButton::clicked, dlg, &QDialog::accept);
    dlg->exec();
    return modifie;
}

// ============================================================================
//  Workflow de statut : Inscrit → Affecté → Validé (→ Inactif)
//  Règle : « Validé » exige une équipe d'au moins 4 membres.
// ============================================================================
bool changerStatut(QWidget *parent, const InfoParticipant &p)
{
    const int effectif = p.aEquipe() ? Participant::effectifEquipe(p.idEquipe) : 0;
    const bool equipeOk = p.aEquipe() && effectif >= kMinEquipe;

    QStringList codes;
    QString aide;
    if (p.statut == "INSCRIT") {
        if (p.aEquipe()) codes << "AFFECTE";
        else aide = "Affectez d'abord ce participant à une équipe pour pouvoir le passer « Affecté » puis « Validé ».";
        codes << "INACTIF";
    } else if (p.statut == "AFFECTE") {
        if (equipeOk) codes << "VALIDE";
        else aide = QString("Validation impossible : l'équipe %1 n'a que %2 membre(s). Une équipe doit avoir au minimum %3 membres.")
                        .arg(p.idEquipe).arg(effectif).arg(kMinEquipe);
        codes << "INACTIF";
    } else if (p.statut == "VALIDE") {
        codes << "AFFECTE" << "INACTIF";
    } else {
        codes << "INSCRIT";
    }

    Fenetre fen = creerFenetre(parent, "Valider le statut", "Workflow : Inscrit → Affecté → Validé", 480, 380);
    QDialog *dlg = fen.dlg.get();
    QVBoxLayout *corps = fen.corps;

    QHBoxLayout *id = new QHBoxLayout();
    id->addWidget(avatar(p));
    QLabel *nom = new QLabel(QString("<b>%1</b><br><span style='color:#64748b'>%2</span>").arg(p.nomComplet(), p.email));
    id->addWidget(nom);
    id->addStretch();
    corps->addLayout(id);

    QHBoxLayout *actuel = new QHBoxLayout();
    actuel->addWidget(new QLabel("Statut actuel :"));
    QString fond, texte;
    couleursStatut(p.statut, fond, texte);
    actuel->addWidget(badge(Metier::libelleStatut(p.statut), fond, texte));
    actuel->addStretch();
    corps->addLayout(actuel);

    QLabel *lbl = new QLabel("Nouveau statut :");
    lbl->setStyleSheet("color: #334155; font-weight: 600;");
    corps->addWidget(lbl);
    QComboBox *cb = new QComboBox();
    for (const QString &c : codes) cb->addItem(Metier::libelleStatut(c), c);
    corps->addWidget(cb);

    if (!aide.isEmpty()) {
        QLabel *a = new QLabel("⚠ " + aide);
        a->setWordWrap(true);
        a->setStyleSheet("color: #9a3412; background-color: #fff7ed; border: 1px solid #fed7aa; border-radius: 8px; padding: 8px; font-size: 12px;");
        corps->addWidget(a);
    }
    corps->addStretch();

    bool modifie = false;
    QHBoxLayout *boutons = new QHBoxLayout();
    boutons->addStretch();
    QPushButton *btnAnnuler = bouton("Annuler", false);
    QPushButton *btnOk = bouton("Enregistrer", true);
    boutons->addWidget(btnAnnuler);
    boutons->addWidget(btnOk);
    corps->addLayout(boutons);
    QObject::connect(btnAnnuler, &QPushButton::clicked, dlg, &QDialog::reject);
    QObject::connect(btnOk, &QPushButton::clicked, dlg, [&]() {
        if (!Participant::changerStatut(p.id, cb->currentData().toString())) {
            QMessageBox::critical(dlg, "Erreur", "Le changement de statut a échoué.");
            return;
        }
        modifie = true;
        dlg->accept();
    });
    dlg->exec();
    return modifie;
}

// ============================================================================
//  Statistiques réelles (données SQL)
// ============================================================================
void statistiques(QWidget *parent)
{
    const QList<InfoParticipant> liste = Participant::lister();
    const int total = liste.size();

    int avecEquipe = 0, valides = 0, esprit = 0, gmail = 0;
    double sommeScore = 0;
    QMap<int, int> parEquipe;
    QMap<QString, int> parStatut, parCategorie, parCompetence;
    int niv[4] = {0, 0, 0, 0};
    QMap<QDate, int> parJour;

    for (const InfoParticipant &p : liste) {
        if (p.aEquipe()) { avecEquipe++; parEquipe[p.idEquipe]++; }
        if (p.statut == "VALIDE") valides++;
        parStatut[p.statut]++;
        const Metier::Engagement e = Metier::calculerEngagement(p);
        sommeScore += e.score;
        parCategorie[e.categorie]++;
        parCompetence[p.competence.isEmpty() ? QString("-") : p.competence]++;
        niv[std::min(3, std::max(1, p.niveau))]++;
        if (p.dateInscription.isValid()) parJour[p.dateInscription]++;
        const QString mail = p.email.toLower();
        if (mail.endsWith("@esprit.tn")) esprit++;
        else if (mail.endsWith("@gmail.com")) gmail++;
    }
    const int autres = std::max(0, total - esprit - gmail);
    const int sansEquipe = total - avecEquipe;
    const double scoreMoyen = total > 0 ? sommeScore / total : 0;

    Fenetre fen = creerFenetre(parent, "Statistiques des participants", "Données en temps réel issues de la base SQL", 900, 660);
    QDialog *dlg = fen.dlg.get();
    QVBoxLayout *root = fen.corps;

    QTabWidget *tabs = new QTabWidget();
    root->addWidget(tabs, 1);

    auto nouvelOnglet = [&](const QString &titre) {
        QWidget *w = new QWidget();
        QVBoxLayout *l = new QVBoxLayout(w);
        l->setContentsMargins(0, 12, 0, 0);
        l->setSpacing(10);
        tabs->addTab(w, titre);
        return l;
    };

    {   // Vue d'ensemble
        QVBoxLayout *l = nouvelOnglet("Vue d'ensemble");
        QHBoxLayout *cartes = new QHBoxLayout();
        cartes->addWidget(carteKpi("Participants", QString::number(total), "#0d1b2a"));
        cartes->addWidget(carteKpi("Avec équipe", QString::number(avecEquipe), "#2563eb"));
        cartes->addWidget(carteKpi("Sans équipe", QString::number(sansEquipe), "#ea580c"));
        cartes->addWidget(carteKpi("Validés", QString::number(valides), "#16a34a"));
        cartes->addWidget(carteKpi("Engagement moyen", QString::number(scoreMoyen, 'f', 0) + " / 100", "#7c3aed"));
        l->addLayout(cartes);
        ChartWidget *c = new ChartWidget();
        c->setDonnees({{"Inscrit", double(parStatut["INSCRIT"]), QColor("#64748b")},
                       {"Affecté", double(parStatut["AFFECTE"]), QColor("#2563eb")},
                       {"Validé", double(parStatut["VALIDE"]), QColor("#16a34a")},
                       {"Inactif", double(parStatut["INACTIF"]), QColor("#dc2626")}},
                      ChartWidget::Anneau, "Répartition par statut (workflow)");
        l->addWidget(c, 1);
    }
    {   // Équipes (minimum 4)
        QVBoxLayout *l = nouvelOnglet("Équipes");
        QList<ChartWidget::Point> pts;
        int completes = 0, incompletes = 0;
        QMap<int, QMap<QString, int>> compParEquipe;
        for (const InfoParticipant &p : liste)
            if (p.aEquipe()) compParEquipe[p.idEquipe][p.competence.isEmpty() ? QString("-") : p.competence]++;
        QMap<QString, int> membresParComp, equipesParComp, completesParComp;
        for (auto it = parEquipe.constBegin(); it != parEquipe.constEnd(); ++it) {
            const bool complete = it.value() >= kMinEquipe;
            if (complete) completes++; else incompletes++;
            QString dom; int max = -1;                       // compétence dominante de l'équipe
            const QMap<QString, int> &cm = compParEquipe[it.key()];
            for (auto c = cm.constBegin(); c != cm.constEnd(); ++c)
                if (c.value() > max) { max = c.value(); dom = c.key(); }
            membresParComp[dom] += it.value();
            equipesParComp[dom]++;
            if (complete) completesParComp[dom]++;
        }
        for (auto it = membresParComp.constBegin(); it != membresParComp.constEnd(); ++it) {
            const bool tout = completesParComp.value(it.key()) == equipesParComp.value(it.key());
            const QString lib = Metier::libelleCompetence(it.key());
            pts.append({lib == "-" ? QString("Non renseigné") : lib, double(it.value()),
                        tout ? QColor("#16a34a") : QColor("#f59e0b")});
        }
        ChartWidget *c = new ChartWidget();
        c->setDonnees(pts, ChartWidget::Barres, QString("Participants en équipe, par compétence (chaque équipe : %1 à %2 membres)").arg(kMinEquipe).arg(kMaxEquipe));
        l->addWidget(c, 1);
        QLabel *r = new QLabel(QString("%1 équipe(s)  ·  <span style='color:#16a34a'><b>%2 complète(s) (≥ %3)</b></span>  ·  "
                                       "<span style='color:#d97706'><b>%4 incomplète(s)</b></span>  ·  "
                                       "<span style='color:#ea580c'><b>%5 participant(s) sans équipe</b></span>")
                                   .arg(parEquipe.size()).arg(completes).arg(kMinEquipe).arg(incompletes).arg(sansEquipe));
        r->setTextFormat(Qt::RichText);
        l->addWidget(r);
    }
    {   // Engagement
        QVBoxLayout *l = nouvelOnglet("Engagement");
        ChartWidget *c = new ChartWidget();
        c->setDonnees({{"Actif", double(parCategorie["Actif"]), QColor("#16a34a")},
                       {"Nouveau", double(parCategorie["Nouveau"]), QColor("#2563eb")},
                       {"À surveiller", double(parCategorie["À surveiller"]), QColor("#f59e0b")},
                       {"À risque", double(parCategorie["À risque"]), QColor("#dc2626")},
                       {"Inactif", double(parCategorie["Inactif"]), QColor("#64748b")}},
                      ChartWidget::Anneau, "Répartition par niveau d'engagement");
        l->addWidget(c, 1);
        l->addWidget(new QLabel(QString("Score d'engagement moyen : <b>%1 / 100</b>").arg(QString::number(scoreMoyen, 'f', 1))));
    }
    {   // Inscriptions
        QVBoxLayout *l = nouvelOnglet("Inscriptions");
        QList<ChartWidget::Point> pts;
        const QDate aujourdhui = QDate::currentDate();
        for (int i = 13; i >= 0; --i) {
            const QDate d = aujourdhui.addDays(-i);
            pts.append({d.toString("dd/MM"), double(parJour.value(d, 0)), QColor("#2563eb")});
        }
        ChartWidget *c = new ChartWidget();
        c->setDonnees(pts, ChartWidget::Courbe, "Inscriptions par jour (14 derniers jours)");
        l->addWidget(c, 1);
    }
    {   // Compétences
        QVBoxLayout *l = nouvelOnglet("Compétences");
        QList<ChartWidget::Point> pts;
        for (const QString &code : Metier::codesCompetences())
            pts.append({Metier::libelleCompetence(code), double(parCompetence.value(code, 0)), Fx::couleurCompetence(code)});
        pts.append({"Non renseigné", double(parCompetence.value("-", 0)), QColor("#94a3b8")});
        ChartWidget *c = new ChartWidget();
        c->setDonnees(pts, ChartWidget::Barres, "Répartition par compétence");
        l->addWidget(c, 1);
        l->addWidget(new QLabel(QString("Niveaux : <b>%1</b> débutant(s)  ·  <b>%2</b> intermédiaire(s)  ·  <b>%3</b> avancé(s)")
                                    .arg(niv[1]).arg(niv[2]).arg(niv[3])));
    }
    {   // E-mails
        QVBoxLayout *l = nouvelOnglet("E-mails");
        ChartWidget *c = new ChartWidget();
        c->setDonnees({{"ESPRIT", double(esprit), QColor("#dc2626")},
                       {"Gmail", double(gmail), QColor("#2563eb")},
                       {"Autres", double(autres), QColor("#16a34a")}},
                      ChartWidget::Anneau, "Répartition par domaine e-mail");
        l->addWidget(c, 1);
        const double pct = total > 0 ? esprit * 100.0 / total : 0.0;
        l->addWidget(new QLabel(QString("Étudiants ESPRIT (@esprit.tn) : <b>%1</b> (%2 %)").arg(esprit).arg(QString::number(pct, 'f', 1))));
    }

    QHBoxLayout *boutons = new QHBoxLayout();
    QPushButton *btnPng = bouton("Exporter l'onglet en PNG", false);
    QPushButton *btnFermer = bouton("Fermer", true);
    boutons->addWidget(btnPng);
    boutons->addStretch();
    boutons->addWidget(btnFermer);
    root->addLayout(boutons);

    QObject::connect(btnPng, &QPushButton::clicked, dlg, [&]() {
        const QString f = QFileDialog::getSaveFileName(dlg, "Exporter en PNG", desktop() + "/statistiques_participants.png", "Images PNG (*.png)");
        if (f.isEmpty()) return;
        if (tabs->currentWidget()->grab().save(f, "PNG"))
            QMessageBox::information(dlg, "Succès", "Image exportée avec succès !");
        else
            QMessageBox::critical(dlg, "Erreur", "Impossible d'enregistrer l'image.");
    });
    QObject::connect(btnFermer, &QPushButton::clicked, dlg, &QDialog::accept);
    dlg->exec();
}

QString logoBase64()
{
    QByteArray logo;
    QBuffer buf(&logo);
    buf.open(QIODevice::WriteOnly);
    createHackTimeLogoPixmap().save(&buf, "PNG");
    return QString::fromLatin1(logo.toBase64());
}

void imprimerHtml(const QString &html, const QString &fichier, QPageLayout::Orientation orientation, int resolution)
{
    QPdfWriter pdf(fichier);
    pdf.setPageSize(QPageSize(QPageSize::A4));
    pdf.setPageOrientation(orientation);
    pdf.setResolution(resolution);
    QTextDocument doc;
    doc.setHtml(html);
    doc.print(&pdf);
}

// ============================================================================
//  Rapport de progression (PDF)
// ============================================================================
void rapportProgression(QWidget *parent)
{
    const QList<InfoParticipant> liste = Participant::lister();
    if (liste.isEmpty()) {
        QMessageBox::information(parent, "Rapport", "Aucun participant à analyser.");
        return;
    }
    const QString fichier = QFileDialog::getSaveFileName(parent, "Générer le rapport de progression",
                                desktop() + "/rapport_progression.pdf", "Documents PDF (*.pdf)");
    if (fichier.isEmpty()) return;

    const int total = liste.size();
    QMap<QString, int> parStatut, parCat;
    QMap<int, QList<InfoParticipant>> equipes;
    double somme = 0;
    int sansEquipe = 0;
    struct Risque { InfoParticipant p; int score; };
    QList<Risque> risques;
    for (const InfoParticipant &p : liste) {
        const Metier::Engagement e = Metier::calculerEngagement(p);
        somme += e.score;
        parStatut[p.statut]++;
        parCat[e.categorie]++;
        if (p.aEquipe()) equipes[p.idEquipe].append(p); else sansEquipe++;
        if (e.categorie == "À risque") risques.append({p, e.score});
    }
    std::sort(risques.begin(), risques.end(), [](const Risque &a, const Risque &b) { return a.score < b.score; });

    auto pct = [&](int n) { return QString::number(total > 0 ? n * 100.0 / total : 0.0, 'f', 1) + " %"; };

    int incompletes = 0;
    for (auto it = equipes.constBegin(); it != equipes.constEnd(); ++it)
        if (it.value().size() < kMinEquipe) incompletes++;

    QString html =
        "<html><head><style>"
        "body { font-family: Helvetica, Arial, sans-serif; color: #0f172a; }"
        "h1 { color: #0d1b2a; font-size: 22px; margin: 6px 0 2px 0; }"
        "h2 { color: #2563eb; font-size: 15px; margin: 18px 0 6px 0; border-bottom: 1px solid #cbd5e1; }"
        "p { color: #475569; font-size: 11px; }"
        "table { border-collapse: collapse; width: 100%; }"
        "th { background-color: #0d1b2a; color: #ffffff; font-size: 11px; padding: 6px; text-align: left; border: 1px solid #0d1b2a; }"
        "td { font-size: 11px; padding: 6px; border: 1px solid #cbd5e1; }"
        "</style></head><body>";
    html += "<table width='100%'><tr><td style='border:none; background-color:#0d1b2a;' align='center'><img src='data:image/png;base64," +
            logoBase64() + "' width='180' height='49'/></td></tr></table>";
    html += "<h1>Rapport de progression - Participants</h1>";
    html += "<p>Généré le " + QDate::currentDate().toString("dd/MM/yyyy") + " - Plateforme HackTime</p>";

    html += "<h2>1. Chiffres clés</h2><table width='100%'><tr><th>Indicateur</th><th>Valeur</th></tr>";
    html += QString("<tr><td>Participants inscrits</td><td>%1</td></tr>").arg(total);
    html += QString("<tr><td>Participants avec équipe</td><td>%1 (%2)</td></tr>").arg(total - sansEquipe).arg(pct(total - sansEquipe));
    html += QString("<tr><td>Participants sans équipe</td><td>%1 (%2)</td></tr>").arg(sansEquipe).arg(pct(sansEquipe));
    html += QString("<tr><td>Nombre d'équipes</td><td>%1 (dont %2 incomplète(s), minimum %3 membres)</td></tr>")
                .arg(equipes.size()).arg(incompletes).arg(kMinEquipe);
    html += QString("<tr><td>Score d'engagement moyen</td><td>%1 / 100</td></tr></table>").arg(QString::number(somme / total, 'f', 1));

    html += "<h2>2. Avancement par statut</h2><table width='100%'><tr><th>Statut</th><th>Participants</th><th>Part</th></tr>";
    for (const QString &s : QStringList{"INSCRIT", "AFFECTE", "VALIDE", "INACTIF"})
        html += QString("<tr><td>%1</td><td>%2</td><td>%3</td></tr>").arg(Metier::libelleStatut(s)).arg(parStatut[s]).arg(pct(parStatut[s]));
    html += "</table>";

    html += "<h2>3. Niveau d'engagement</h2><table width='100%'><tr><th>Catégorie</th><th>Participants</th><th>Part</th></tr>";
    for (const QString &c : QStringList{"Actif", "Nouveau", "À surveiller", "À risque", "Inactif"})
        html += QString("<tr><td>%1</td><td>%2</td><td>%3</td></tr>").arg(c).arg(parCat[c]).arg(pct(parCat[c]));
    html += "</table>";

    html += "<h2>4. Équipes</h2><table width='100%'><tr><th>Équipe</th><th>Membres</th><th>Effectif</th><th>État</th><th>Niveau moyen</th></tr>";
    for (auto it = equipes.constBegin(); it != equipes.constEnd(); ++it) {
        QStringList noms;
        double sn = 0;
        for (const InfoParticipant &p : it.value()) { noms << p.nomComplet(); sn += p.niveau; }
        html += QString("<tr><td>%1</td><td>%2</td><td>%3</td><td>%4</td><td>%5</td></tr>")
                    .arg(nomsEquipesExistantes(liste).value(it.key(), "Équipe")).arg(noms.join(", ")).arg(it.value().size())
                    .arg(etatEquipe(it.value().size()))
                    .arg(QString::number(sn / it.value().size(), 'f', 1));
    }
    html += "</table>";

    html += "<h2>5. Participants à risque</h2>";
    if (risques.isEmpty()) {
        html += "<p>Aucun participant à risque.</p>";
    } else {
        html += "<table width='100%'><tr><th>Participant</th><th>Score</th><th>Motif</th></tr>";
        for (const Risque &r : risques)
            html += QString("<tr><td>%1</td><td>%2</td><td>%3</td></tr>").arg(r.p.nomComplet()).arg(r.score).arg(Metier::motifRisque(r.p));
        html += "</table>";
    }
    html += "</body></html>";

    imprimerHtml(html, fichier, QPageLayout::Portrait, 96);
    QMessageBox::information(parent, "Succès", "Rapport de progression généré avec succès !");
    QDesktopServices::openUrl(QUrl::fromLocalFile(fichier));
}

// ============================================================================
//  EXPORT : choix du participant puis fiche individuelle (PDF / Excel)
// ============================================================================
enum class ChoixExport { Annule, Fiche, ListeComplete };

ChoixExport choisirParticipant(QWidget *parent, const QString &titre, InfoParticipant &choisi, bool avecListe = true, bool certificat = false)
{
    const QList<InfoParticipant> tous = Participant::lister("", 0);
    Fenetre fen = creerFenetre(parent, titre,
        certificat ? "Choisissez un participant dans la liste : seuls les participants « Validé » peuvent recevoir un certificat."
                   : "Choisissez un participant : sa fiche complète (contact, équipe, activité, engagement) sera exportée.", 560, 560);
    QDialog *dlg = fen.dlg.get();
    QVBoxLayout *corps = fen.corps;

    QLineEdit *recherche = new QLineEdit();
    recherche->setPlaceholderText("🔍  Rechercher par nom, prénom, e-mail ou téléphone");
    corps->addWidget(recherche);

    QListWidget *liste = new QListWidget();
    const QMap<int, QString> nomsEq = nomsEquipesExistantes(tous);
    for (int i = 0; i < tous.size(); ++i) {
        const InfoParticipant &p = tous[i];
        QListWidgetItem *it = new QListWidgetItem(certificat
            ? QString("%1   %2   ·   %3   ·   %4").arg(p.statut == "VALIDE" ? QString("🎓") : QString("🔒"), p.nomComplet(), nomCompetenceAffiche(p),
                  p.statut == "VALIDE" ? QString("Validé : certificat disponible") : QString("non validé (%1)").arg(Metier::libelleStatut(p.statut)))
            : QString("%1   ·   %2   ·   %3")
            .arg(p.nomComplet(), p.email, p.aEquipe() ? nomsEq.value(p.idEquipe, "Équipe") : QString("sans équipe")));
        if (certificat && p.statut != "VALIDE") {
            it->setFlags(it->flags() & ~(Qt::ItemIsEnabled | Qt::ItemIsSelectable));       // grisé : pas de certificat
            it->setForeground(QColor("#94a3b8"));
        } else if (certificat) {
            it->setForeground(QColor("#166534"));
            QFont f = it->font(); f.setBold(true); it->setFont(f);
        }
        it->setData(Qt::UserRole, i);
        it->setData(Qt::UserRole + 1, (p.nom + " " + p.prenom + " " + p.email + " " + p.telephone).toLower());
        liste->addItem(it);
    }
    corps->addWidget(liste, 1);

    QLabel *compteur = new QLabel();
    compteur->setStyleSheet("color: #64748b; font-size: 11px;");
    corps->addWidget(compteur);

    QHBoxLayout *boutons = new QHBoxLayout();
    QPushButton *btnListe = bouton("Toute la liste", false);
    QPushButton *btnAnnuler = bouton("Annuler", false);
    QPushButton *btnFiche = bouton(certificat ? "Générer le certificat" : "Exporter la fiche", true);
    btnFiche->setEnabled(false);
    boutons->addWidget(btnListe);
    btnListe->setVisible(avecListe);
    boutons->addStretch();
    boutons->addWidget(btnAnnuler);
    boutons->addWidget(btnFiche);
    corps->addLayout(boutons);

    auto filtrer = [&](const QString &t) {
        const QString q = t.trimmed().toLower();
        int visibles = 0;
        for (int i = 0; i < liste->count(); ++i) {
            const bool ok = q.isEmpty() || liste->item(i)->data(Qt::UserRole + 1).toString().contains(q);
            liste->item(i)->setHidden(!ok);
            if (ok) visibles++;
        }
        compteur->setText(QString("%1 participant(s)").arg(visibles));
    };
    filtrer(QString());
    QObject::connect(recherche, &QLineEdit::textChanged, dlg, filtrer);
    QObject::connect(liste, &QListWidget::currentItemChanged, dlg, [&]() { btnFiche->setEnabled(liste->currentItem() != nullptr); });

    ChoixExport resultat = ChoixExport::Annule;
    auto valider = [&]() {
        if (!liste->currentItem()) return;
        choisi = tous[liste->currentItem()->data(Qt::UserRole).toInt()];
        resultat = ChoixExport::Fiche;
        dlg->accept();
    };
    QObject::connect(btnFiche, &QPushButton::clicked, dlg, valider);
    QObject::connect(liste, &QListWidget::itemDoubleClicked, dlg, valider);
    QObject::connect(btnListe, &QPushButton::clicked, dlg, [&]() { resultat = ChoixExport::ListeComplete; dlg->accept(); });
    QObject::connect(btnAnnuler, &QPushButton::clicked, dlg, &QDialog::reject);

    dlg->exec();
    return resultat;
}

// Historique réel + évènement d'inscription déduit de la date d'inscription (participants créés avant le journal)
QList<EvenementHistorique> historiqueComplet(const InfoParticipant &p)
{
    QList<EvenementHistorique> h = Participant::historique(p.id);
    bool aInscription = false;
    for (const EvenementHistorique &e : h) if (e.code == "INSCRIPTION") aInscription = true;
    if (!aInscription && p.dateInscription.isValid()) {
        EvenementHistorique e;
        e.date = QDateTime(p.dateInscription, QTime(0, 0));
        e.code = "INSCRIPTION";
        h.prepend(e);
    }
    return h;
}

QString htmlFiche(const InfoParticipant &p)
{
    const Metier::Engagement e = Metier::calculerEngagement(p);
    const QList<InfoParticipant> equipe = membresEquipe(p.idEquipe);
    const QList<EvenementHistorique> hist = historiqueComplet(p);

    QString fond, texte;
    couleursStatut(p.statut, fond, texte);

    auto ligne = [](const QString &k, const QString &v) {
        return QString("<tr><td width='32%' bgcolor='#f1f5f9' style='color:#475569; font-weight:bold;'>%1</td><td>%2</td></tr>").arg(k, v);
    };
    auto titre = [](const QString &t) {
        return QString("<h2>%1</h2>").arg(t);
    };

    QString h =
        "<html><head><style>"
        "body { font-family: Helvetica, Arial, sans-serif; color: #0f172a; }"
        "h2 { color: #0d1b2a; font-size: 14px; margin: 16px 0 6px 0; border-bottom: 2px solid #f26b0f; padding-bottom: 3px; }"
        "table { border-collapse: collapse; width: 100%; }"
        "th { background-color: #0d1b2a; color: #ffffff; font-size: 11px; padding: 6px; text-align: left; border: 1px solid #0d1b2a; }"
        "td { font-size: 11px; padding: 6px; border: 1px solid #cbd5e1; }"
        "p { font-size: 10px; color: #64748b; }"
        "</style></head><body>";

    h += "<table width='100%'><tr><td bgcolor='#0d1b2a' style='border:1px solid #0d1b2a;' width='34%' align='center'><img src='data:image/png;base64," +
         logoBase64() + "' width='160' height='44'/></td>"
         "<td bgcolor='#0d1b2a' style='border:1px solid #0d1b2a; color:#ffffff;'>"
         "<span style='font-size:19px; font-weight:bold; color:#ffffff;'>" + p.nomComplet().toHtmlEscaped() + "</span><br/>"
         "<span style='font-size:11px; color:#94a3b8;'>Fiche participant - HackTime · éditée le " +
         QDate::currentDate().toString("dd/MM/yyyy") + "</span></td></tr></table>";

    h += titre("1. Coordonnées");
    h += "<table width='100%'>";
    h += ligne("Identifiant", p.id.toHtmlEscaped());
    h += ligne("Nom", p.nom.toHtmlEscaped());
    h += ligne("Prénom", p.prenom.toHtmlEscaped());
    h += ligne("E-mail", "<span style='color:#2563eb;'>" + p.email.toHtmlEscaped() + "</span>");
    h += ligne("Téléphone", p.telephone.toHtmlEscaped());
    h += "</table>";

    h += titre("2. Profil et statut");
    h += "<table width='100%'>";
    h += ligne("Compétence principale", nomCompetenceAffiche(p).toHtmlEscaped());
    h += ligne("Niveau", Metier::libelleNiveau(p.niveau));
    h += ligne("Statut", QString("<span style='color:%1; font-weight:bold;'>%2</span>").arg(texte, Metier::libelleStatut(p.statut)));
    h += ligne("Date d'inscription", dateTexte(p.dateInscription));
    h += ligne("Relances reçues", QString::number(p.nbRelances));
    h += "</table>";

    h += titre("3. Équipe");
    if (!p.aEquipe()) {
        h += "<table width='100%'>" + ligne("Équipe", "Ce participant n'a pas encore d'équipe.") + "</table>";
    } else {
        h += "<table width='100%'>";
        h += ligne("Équipe", QString("n° %1").arg(p.idEquipe));
        h += ligne("Effectif", QString("%1 membre(s) (minimum %2) - %3").arg(equipe.size()).arg(kMinEquipe).arg(etatEquipe(equipe.size())));
        h += "</table><br/><table width='100%'><tr><th>Membre</th><th>E-mail</th><th>Téléphone</th><th>Compétence</th><th>Niveau</th></tr>";
        for (const InfoParticipant &m : equipe) {
            const bool moi = (m.id == p.id);
            h += QString("<tr%1><td>%2%3</td><td>%4</td><td>%5</td><td>%6</td><td>%7</td></tr>")
                     .arg(moi ? " bgcolor='#dbeafe'" : "")
                     .arg(m.nomComplet().toHtmlEscaped(), moi ? " <b>(ce participant)</b>" : "")
                     .arg(m.email.toHtmlEscaped(), m.telephone, nomCompetenceAffiche(m), Metier::libelleNiveau(m.niveau));
        }
        h += "</table>";
    }

    h += titre(QString("4. Engagement : %1 / 100 (%2)").arg(e.score).arg(e.categorie));
    h += QString("<table width='100%'><tr><td bgcolor='%1' width='%2%' style='border:none;'>&nbsp;</td><td bgcolor='#e2e8f0' style='border:none;'>&nbsp;</td></tr></table><br/>")
             .arg(e.couleurTexte).arg(std::max(1, e.score));
    h += "<table width='100%'><tr><th>Critère</th><th width='16%'>Points</th></tr>";
    for (const Metier::CritereEngagement &c : e.details)
        h += QString("<tr><td>%1</td><td>%2 / %3</td></tr>").arg(c.libelle.toHtmlEscaped()).arg(c.points).arg(c.maximum);
    h += "</table>";

    h += titre("5. Historique : ce que le participant a fait");
    if (hist.isEmpty()) {
        h += "<p>Aucune activité enregistrée pour le moment.</p>";
    } else {
        h += "<table width='100%'><tr><th width='24%'>Date</th><th>Activité</th></tr>";
        for (const EvenementHistorique &ev : hist)
            h += QString("<tr><td>%1</td><td>%2</td></tr>")
                     .arg(ev.date.toString("dd/MM/yyyy HH:mm"), Metier::libelleEvenement(ev).toHtmlEscaped());
        h += "</table>";
    }
    h += "<p>HackTime Platform © 2026 - Document généré automatiquement.</p></body></html>";
    return h;
}

QList<FeuilleXlsx> feuillesFiche(const InfoParticipant &p)
{
    const Metier::Engagement e = Metier::calculerEngagement(p);
    const QList<InfoParticipant> equipe = membresEquipe(p.idEquipe);
    const QList<EvenementHistorique> hist = historiqueComplet(p);

    FeuilleXlsx fiche;
    fiche.nom = "Fiche";
    fiche.filtre = false;
    fiche.largeurs = {28, 46};
    fiche.lignes.append(QVariantList() << "Information" << "Valeur");
    fiche.lignes.append(QVariantList() << "Identifiant" << p.id);
    fiche.lignes.append(QVariantList() << "Nom" << p.nom);
    fiche.lignes.append(QVariantList() << "Prénom" << p.prenom);
    fiche.lignes.append(QVariantList() << "E-mail" << p.email);
    fiche.lignes.append(QVariantList() << "Téléphone" << p.telephone);
    fiche.lignes.append(QVariantList() << "Compétence principale" << nomCompetenceAffiche(p));
    fiche.lignes.append(QVariantList() << "Niveau" << Metier::libelleNiveau(p.niveau));
    fiche.lignes.append(QVariantList() << "Statut" << Metier::libelleStatut(p.statut));
    fiche.lignes.append(QVariantList() << "Date d'inscription" << dateTexte(p.dateInscription));
    fiche.lignes.append(QVariantList() << "Équipe" << (p.aEquipe() ? QString("Équipe %1").arg(p.idEquipe) : QString("Aucune")));
    fiche.lignes.append(QVariantList() << "Effectif de l'équipe" << (p.aEquipe() ? QString("%1 membre(s) - %2").arg(equipe.size()).arg(etatEquipe(equipe.size())) : QString("-")));
    fiche.lignes.append(QVariantList() << "Relances reçues" << p.nbRelances);
    fiche.lignes.append(QVariantList() << "Score d'engagement" << QString("%1 / 100 (%2)").arg(e.score).arg(e.categorie));

    FeuilleXlsx feqp;
    feqp.nom = "Équipe";
    feqp.largeurs = {26, 30, 14, 20, 16, 14};
    feqp.lignes.append(QVariantList() << "Membre" << "E-mail" << "Téléphone" << "Compétence" << "Niveau" << "Participant exporté");
    for (const InfoParticipant &m : equipe)
        feqp.lignes.append(QVariantList() << m.nomComplet() << m.email << m.telephone << nomCompetenceAffiche(m)
                                          << Metier::libelleNiveau(m.niveau) << (m.id == p.id ? "oui" : ""));
    if (equipe.isEmpty())
        feqp.lignes.append(QVariantList() << "Pas encore d'équipe");

    FeuilleXlsx feng;
    feng.nom = "Engagement";
    feng.filtre = false;
    feng.largeurs = {56, 10, 10};
    feng.lignes.append(QVariantList() << "Critère" << "Points" << "Maximum");
    for (const Metier::CritereEngagement &c : e.details)
        feng.lignes.append(QVariantList() << c.libelle << c.points << c.maximum);
    feng.lignes.append(QVariantList() << "TOTAL" << e.score << 100);

    FeuilleXlsx fhis;
    fhis.nom = "Historique";
    fhis.largeurs = {20, 56};
    fhis.lignes.append(QVariantList() << "Date" << "Activité");
    for (const EvenementHistorique &ev : hist)
        fhis.lignes.append(QVariantList() << ev.date.toString("dd/MM/yyyy HH:mm") << Metier::libelleEvenement(ev));
    if (hist.isEmpty())
        fhis.lignes.append(QVariantList() << "-" << "Aucune activité enregistrée");

    return {fiche, feqp, feng, fhis};
}

// ============================================================================
//  CERTIFICAT DE PARTICIPATION (PDF paysage dessiné par le code)
// ============================================================================
void dessinerVague(QPainter &p, const QPainterPath &chemin, const QColor &c)
{
    p.setPen(Qt::NoPen);
    p.setBrush(c);
    p.drawPath(chemin);
}

void dessinerPoints(QPainter &p, double x, double y, int lignes, int colonnes, const QColor &c)
{
    p.setPen(Qt::NoPen);
    p.setBrush(c);
    for (int i = 0; i < lignes; ++i)
        for (int j = 0; j < colonnes; ++j)
            p.drawEllipse(QPointF(x + j * 17, y + i * 17), 3.6, 3.6);
}

bool genererCertificat(const InfoParticipant &part, const QString &fichier)
{
    const int L = 1500, H = 1060;                       // repère de dessin (ratio A4 paysage)
    QPdfWriter pdf(fichier);
    pdf.setPageSize(QPageSize(QPageSize::A4));
    pdf.setPageOrientation(QPageLayout::Landscape);
    pdf.setResolution(300);
    pdf.setPageMargins(QMarginsF(0, 0, 0, 0));

    QPainter p(&pdf);
    if (!p.isActive()) return false;
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setWindow(0, 0, L, H);
    p.setViewport(0, 0, pdf.width(), pdf.height());

    const QColor marine("#0d1b2a"), teal("#1fa592"), tealClair("#8dd9cb"), tealMoyen("#3ab5a3"), orange("#f26b0f");

    p.fillRect(0, 0, L, H, QColor("#fbfdfd"));

    // vagues décoratives
    QPainterPath v1; v1.moveTo(0, 0); v1.lineTo(560, 0);
    v1.cubicTo(430, 90, 260, 70, 140, 150); v1.cubicTo(70, 195, 20, 230, 0, 250); v1.closeSubpath();
    dessinerVague(p, v1, tealClair);
    QPainterPath v2; v2.moveTo(640, 0); v2.lineTo(L, 0); v2.lineTo(L, 170);
    v2.cubicTo(1250, 190, 1100, 40, 900, 60); v2.cubicTo(790, 70, 700, 40, 640, 0); v2.closeSubpath();
    dessinerVague(p, v2, tealMoyen);
    QPainterPath v3; v3.moveTo(0, H); v3.lineTo(0, 740);
    v3.cubicTo(40, 800, 60, 960, 160, 990); v3.cubicTo(230, 1010, 270, 1040, 300, H); v3.closeSubpath();
    dessinerVague(p, v3, tealMoyen);
    QPainterPath v4; v4.moveTo(L, H); v4.lineTo(L, 880);
    v4.cubicTo(1400, 900, 1380, 980, 1300, 1000); v4.cubicTo(1230, 1015, 1200, 1040, 1180, H); v4.closeSubpath();
    dessinerVague(p, v4, tealClair);

    dessinerPoints(p, 38, 38, 6, 5, QColor(255, 255, 255, 235));
    dessinerPoints(p, L - 110, H - 270, 6, 5, tealMoyen);

    // courbe fine + pastilles
    p.setPen(QPen(marine, 2.2));
    p.setBrush(Qt::NoBrush);
    QPainterPath c1; c1.moveTo(1120, 0); c1.cubicTo(1230, 180, 1330, 230, L - 60, 215);
    p.drawPath(c1);
    p.setPen(Qt::NoPen); p.setBrush(teal);
    p.drawEllipse(QPointF(L - 70, 215), 24, 24);
    p.drawEllipse(QPointF(L - 28, 190), 11, 11);

    // logo HackTime sur pastille bleu nuit
    p.setBrush(marine);
    p.drawRoundedRect(QRectF(L / 2 - 135, 70, 270, 74), 37, 37);
    p.drawPixmap(QRectF(L / 2 - 105, 76, 210, 57), createHackTimeLogoPixmap(), QRectF(0, 0, 220, 60));

    // titre
    p.setPen(marine);
    QFont f("Helvetica", 1); f.setPixelSize(64); f.setBold(true);
    p.setFont(f);
    p.drawText(QRectF(0, 175, L, 80), Qt::AlignCenter, "CERTIFICAT DE PARTICIPATION");
    p.setPen(QPen(orange, 4));
    p.drawLine(L / 2 - 70, 268, L / 2 + 70, 268);

    p.setPen(marine);
    f.setPixelSize(24); f.setBold(true); p.setFont(f);
    p.drawText(QRectF(0, 300, L, 34), Qt::AlignCenter, "REMIS À");

    // nom
    QFont fn("Georgia", 1); fn.setPixelSize(104);
    fn.setStyleHint(QFont::Serif);
    p.setFont(fn);
    p.setPen(teal);
    QString nom = part.nomComplet();
    {
        QStringList mots = nom.split(' ', Qt::SkipEmptyParts);
        for (QString &m : mots) m = m.left(1).toUpper() + m.mid(1).toLower();
        nom = mots.join(' ');
    }
    p.drawText(QRectF(100, 335, L - 200, 140), Qt::AlignCenter, nom);
    p.setPen(QPen(teal, 3));
    p.drawLine(230, 490, L - 230, 490);

    // texte
    const QList<InfoParticipant> equipe = membresEquipe(part.idEquipe);
    QString texte = QString("a participé avec succès au hackathon HackTime au sein de l'équipe n° %1 (%2 membres), "
                            "dans la compétition « %3 » (niveau %4). Ce certificat atteste son engagement et sa contribution "
                            "tout au long de l'événement.")
                        .arg(part.idEquipe).arg(equipe.size())
                        .arg(part.competition.isEmpty() ? nomCompetenceAffiche(part) : part.competition, Metier::libelleNiveau(part.niveau).toLower());
    f.setBold(false); f.setPixelSize(30); p.setFont(f);
    p.setPen(marine);
    p.drawText(QRectF(210, 520, L - 420, 140), Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, texte);

    // identifiant + date
    f.setBold(true); f.setPixelSize(27); p.setFont(f);
    p.drawText(QRectF(0, 690, L, 36), Qt::AlignCenter,
               QString("IDENTIFIANT : HT-%1-%2").arg(QDate::currentDate().year()).arg(part.id.rightJustified(4, '0')));
    p.drawText(QRectF(0, 735, L, 36), Qt::AlignCenter,
               QString("DATE D'ÉMISSION : %1").arg(QDate::currentDate().toString("dd/MM/yyyy")));

    // sceau central
    const QPointF cs(L / 2, 880);
    p.setPen(QPen(teal, 5)); p.setBrush(QColor("#ffffff"));
    p.drawEllipse(cs, 64, 64);
    p.setPen(QPen(orange, 2)); p.setBrush(Qt::NoBrush);
    p.drawEllipse(cs, 53, 53);
    f.setPixelSize(23); f.setBold(true); p.setFont(f);
    p.setPen(marine);
    p.drawText(QRectF(cs.x() - 60, cs.y() - 30, 120, 34), Qt::AlignCenter, "HACK");
    p.setPen(orange);
    p.drawText(QRectF(cs.x() - 60, cs.y() - 4, 120, 34), Qt::AlignCenter, "TIME");
    p.setPen(teal);
    f.setPixelSize(13); p.setFont(f);
    p.drawText(QRectF(cs.x() - 60, cs.y() + 24, 120, 20), Qt::AlignCenter, "OFFICIEL");

    // signatures
    p.setPen(QPen(teal, 3));
    p.drawLine(250, 880, 590, 880);
    p.drawLine(L - 590, 880, L - 250, 880);
    p.setPen(marine);
    f.setPixelSize(27); f.setBold(true); p.setFont(f);
    p.drawText(QRectF(250, 892, 340, 34), Qt::AlignCenter, "COMITÉ D'ORGANISATION");
    p.drawText(QRectF(L - 590, 892, 340, 34), Qt::AlignCenter, "DIRECTION HACKTIME");
    p.setPen(QColor("#475569"));
    f.setBold(false); f.setPixelSize(24); p.setFont(f);
    p.drawText(QRectF(250, 928, 340, 30), Qt::AlignCenter, "Responsable du hackathon");
    p.drawText(QRectF(L - 590, 928, 340, 30), Qt::AlignCenter, "Direction de la plateforme");

    p.end();
    return true;
}


// Certificat basé sur le modèle graphique (certificat_modele.png) : le code remplit les espaces vides
// (nom, identifiant, date, texte de l'équipe) à partir des données du participant.
bool genererCertificatModele(const InfoParticipant &part, const QString &fichier)
{
    const QPixmap modele(":/certificat_modele.png");
    if (modele.isNull()) return genererCertificat(part, fichier);     // secours : certificat dessiné par le code

    const int L = modele.width(), H = modele.height();
    QPdfWriter pdf(fichier);
    pdf.setPageSize(QPageSize(QPageSize::A4));
    pdf.setPageOrientation(QPageLayout::Landscape);
    pdf.setResolution(300);
    pdf.setPageMargins(QMarginsF(0, 0, 0, 0));

    QPainter p(&pdf);
    if (!p.isActive()) return false;
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.setWindow(0, 0, L, H);
    p.setViewport(0, 0, pdf.width(), pdf.height());
    p.drawPixmap(0, 0, modele);

    const QColor marine("#0d1b2a"), teal("#1fa592");

    // nom du participant (entre « REMIS À » et la ligne)
    QString nom = part.nomComplet();
    {
        QStringList mots = nom.split(' ', Qt::SkipEmptyParts);
        for (QString &m : mots) m = m.left(1).toUpper() + m.mid(1).toLower();
        nom = mots.join(' ');
    }
    QFont fn("Georgia", 1);
    fn.setStyleHint(QFont::Serif);
    int taille = 108;
    fn.setPixelSize(taille);
    while (QFontMetrics(fn).horizontalAdvance(nom) > L - 360 && taille > 40) fn.setPixelSize(--taille);
    p.setFont(fn);
    p.setPen(teal);
    p.drawText(QRectF(100, 330, L - 200, 130), Qt::AlignCenter, nom);

    // texte de participation (remplace le texte d'exemple : fond blanc du modèle)
    const QList<InfoParticipant> equipe = membresEquipe(part.idEquipe);
    p.fillRect(QRectF(150, 482, L - 300, 150), QColor("#ffffff"));
    QFont f("Helvetica", 1);
    f.setPixelSize(31);
    p.setFont(f);
    p.setPen(marine);
    const QString texte = QString("a participé avec succès au hackathon HackTime au sein de l'équipe n° %1 (%2 membres), "
                                  "dans la compétition « %3 » (niveau %4). Ce certificat atteste son engagement.")
                              .arg(part.idEquipe).arg(equipe.size())
                              .arg(part.competition.isEmpty() ? nomCompetenceAffiche(part) : part.competition, Metier::libelleNiveau(part.niveau).toLower());
    p.drawText(QRectF(195, 492, L - 390, 140), Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, texte);

    // identifiant et date, à droite des libellés « IDENTIFIANT : » et « DATE D'ÉMISSION : »
    f.setBold(true);
    f.setPixelSize(32);
    p.setFont(f);
    p.drawText(QRectF(778, 640, 600, 46), Qt::AlignLeft | Qt::AlignVCenter,
               QString("HT-%1-%2").arg(QDate::currentDate().year()).arg(part.id.rightJustified(4, '0')));
    p.drawText(QRectF(825, 687, 600, 46), Qt::AlignLeft | Qt::AlignVCenter,
               QDate::currentDate().toString("dd/MM/yyyy"));

    p.end();
    return true;
}

} // namespace
static QPixmap createHackTimeLogoPixmap() {
    QPixmap pixmap(220, 60);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);

    QRectF iconRect(5, 5, 50, 50);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(13, 27, 42));
    painter.drawRoundedRect(iconRect, 10, 10);

    QRectF clockRect(10, 10, 40, 40);

    QPen bluePen(QColor(0, 122, 255), 3);
    painter.setPen(bluePen);
    painter.drawArc(clockRect, 45 * 16, 270 * 16);

    QPen orangePen(QColor(242, 107, 15), 3);
    painter.setPen(orangePen);
    painter.drawArc(clockRect, 15 * 16, 60 * 16);

    QFont codeFont("Arial", 8, QFont::Bold);
    painter.setFont(codeFont);
    painter.setPen(QColor(242, 107, 15));
    painter.drawText(QRectF(20, 6, 20, 12), Qt::AlignCenter, "</>");

    painter.setPen(QPen(QColor(0, 122, 255), 2, Qt::SolidLine, Qt::RoundCap));
    painter.drawLine(30, 30, 22, 22);
    painter.drawLine(30, 30, 42, 24);

    painter.setPen(QPen(QColor(242, 107, 15), 2));
    painter.drawLine(14, 30, 17, 30);
    painter.drawLine(43, 30, 46, 30);
    painter.drawLine(30, 43, 30, 46);

    QFont titleFont("Arial", 18, QFont::Bold);
    painter.setFont(titleFont);

    painter.setPen(QColor(255, 255, 255));
    painter.drawText(65, 32, "Hack");

    painter.setPen(QColor(242, 107, 15));
    painter.drawText(122, 32, "Time");

    QFont subFont("Arial", 5, QFont::Bold);
    painter.setFont(subFont);
    painter.setPen(QColor(148, 163, 184));
    painter.drawText(66, 45, "GESTION INTELLIGENTE DE HACKATHONS");

    return pixmap;
}

QWidget* ModuleParticipants::createActionButtonsWidget(int row)
{
    QWidget *actionsWidget = new QWidget();
    QHBoxLayout *actionsLayout = new QHBoxLayout(actionsWidget);
    actionsLayout->setContentsMargins(0, 0, 0, 0);
    actionsLayout->setSpacing(6);
    actionsLayout->setAlignment(Qt::AlignCenter);

    QPushButton *btnVoir = new QPushButton("👁");
    QPushButton *btnModif = new QPushButton("✏");
    QPushButton *btnSuppr = new QPushButton("🗑️");

    QString btnStyle = "QPushButton { border: none; background: transparent; font-size: 14px; }"
                       "QPushButton:hover { font-size: 16px; }";
    btnVoir->setStyleSheet(btnStyle);
    btnModif->setStyleSheet(btnStyle);
    btnSuppr->setStyleSheet(btnStyle);

    connect(btnVoir, &QPushButton::clicked, this, [this, row]() { onVoirParticipantClicked(row); });
    connect(btnModif, &QPushButton::clicked, this, [this, row]() { onModifierParticipantClicked(row); });
    connect(btnSuppr, &QPushButton::clicked, this, [this, row]() { onSupprimerParticipantClicked(row); });

    actionsLayout->addWidget(btnVoir);
    actionsLayout->addWidget(btnModif);
    actionsLayout->addWidget(btnSuppr);

    return actionsWidget;
}

void ModuleParticipants::updateCounters()
{
    Participant p;
    int totalSQL = p.calculerTotalParticipants();
    // « Nouveaux inscrits » = statut Inscrit (pas encore d'équipe) ou inscrits depuis moins de 7 jours
    int nouveaux = 0;
    for (const InfoParticipant &i : Participant::lister())
        if (i.statut == "INSCRIT" || (i.dateInscription.isValid() && i.dateInscription.daysTo(QDate::currentDate()) <= 7 && i.statut != "INACTIF")) nouveaux++;

    if (lblActifs && table) {
        lblActifs->setText(QString::number(totalSQL));
    }
    if (lblNouveaux) {
        lblNouveaux->setText(QString::number(nouveaux));
    }
}

int ModuleParticipants::ligneSelectionnee() const
{
    if (!table) return -1;
    const QList<QTableWidgetItem*> items = table->selectedItems();
    if (items.isEmpty()) return -1;
    return items.first()->row();
}

const InfoParticipant *ModuleParticipants::participantDeLigne(int row) const
{
    if (!table || row < 0 || row >= table->rowCount() || !table->item(row, 0)) return nullptr;
    const QString id = table->item(row, 0)->data(Qt::UserRole).toString();
    for (const InfoParticipant &p : m_liste)
        if (p.id == id) return &p;
    return nullptr;
}

// Nom de la compétition d'une équipe (table EQUIPE de la gestion Compétitions/Équipes).
// Résultat mis en cache ; si la table ou la colonne n'existe pas encore, on renvoie "".
static QHash<int, QString> g_cacheCompetition;
static bool g_competitionIndisponible = false;

static QString nomCompetitionEquipe(int idEquipe)
{
    QHash<int, QString> &cache = g_cacheCompetition;
    if (g_competitionIndisponible) return QString();
    if (cache.contains(idEquipe)) return cache.value(idEquipe);
    QSqlQuery q;
    q.prepare("SELECT C.NOM FROM EQUIPE E JOIN COMPETITION C ON C.ID_COMPETITION = E.ID_COMPETITION "
              "WHERE E.ID_EQUIPE = :e");
    q.bindValue(":e", idEquipe);
    QString nom;
    if (!q.exec()) { g_competitionIndisponible = true; return QString(); }
    if (q.next()) nom = q.value(0).toString();
    cache.insert(idEquipe, nom);
    return nom;
}

void ModuleParticipants::chargerDonneesSQL()
{
    if (!table) return;
    g_cacheCompetition.clear();   // refait à chaque rechargement (les équipes peuvent changer)
    g_competitionIndisponible = false;

    // Recherche (nom, prénom, e-mail, téléphone, équipe) + tri choisi : tout est fait en SQL
    m_liste = Participant::lister(ui->searchBoxPart->text(), ui->comboTriPart->currentIndex());
    table->setRowCount(0);

    int row = 0;
    for (const InfoParticipant &p : m_liste) {
        table->insertRow(row);

        // L'ID n'est pas une colonne visible : il est stocké dans l'item "Participant" (Qt::UserRole)
        QTableWidgetItem *itemNom = new QTableWidgetItem(p.nom + " " + p.prenom);
        itemNom->setData(Qt::UserRole, p.id);
        table->setItem(row, 0, itemNom);
        table->setItem(row, 1, new QTableWidgetItem(p.email));
        table->setItem(row, 2, new QTableWidgetItem(p.telephone));

        QTableWidgetItem *itemEquipe = new QTableWidgetItem(p.aEquipe() ? QString::number(p.idEquipe) : QString("-"));
        itemEquipe->setTextAlignment(Qt::AlignCenter);
        table->setItem(row, 3, itemEquipe);

        // Compétition de l'équipe (lien avec le module Compétitions : EQUIPE -> COMPETITION)
        const QString comp = p.competition.isEmpty() ? nomCompetenceAffiche(p) : p.competition;
        QTableWidgetItem *itemComp = new QTableWidgetItem(comp);
        itemComp->setToolTip(comp);
        table->setItem(row, 5, itemComp);                    // Compétition
        QTableWidgetItem *itemCompetence = new QTableWidgetItem(nomCompetenceAffiche(p));
        itemCompetence->setTextAlignment(Qt::AlignCenter);
        table->setItem(row, 4, itemCompetence);               // Compétence

        // Statut (workflow) : Inscrit / Affecté / Validé / Inactif
        QString fond, texte;
        couleursStatut(p.statut, fond, texte);
        table->setCellWidget(row, 6, creerPastille(Metier::libelleStatut(p.statut), fond, texte, 84));

        // Score d'engagement (métier 2)
        const Metier::Engagement e = Metier::calculerEngagement(p);
        QString court = e.categorie;
        if (court == "À surveiller") court = "Surveiller";
        else if (court == "À risque") court = "Risque";
        table->setCellWidget(row, 7, creerPastille(QString("%1 · %2").arg(e.score).arg(court),
                                                   e.couleurFond, e.couleurTexte, 96,
                                                   QString("Score d'engagement : %1 / 100 (%2)").arg(e.score).arg(e.categorie)));

        table->setCellWidget(row, 8, createActionButtonsWidget(row));
        row++;
    }
    updateCounters();
    showPage(currentPage);
    majCarteAlerte();
}

void ModuleParticipants::setupCustomUi()
{
    // ---- Liaison avec les widgets définis dans mainwindow.ui ----
    table          = ui->tablePart;
    lblActifs      = ui->lblActifsPart;
    lblNouveaux    = ui->lblNouveauxPart;
    paginationLayout = ui->paginationLayoutPart;

    // Curseur "main" sur tous les boutons du .ui
    const auto buttons = m_page->findChildren<QPushButton*>();
    for (QPushButton *b : buttons)
        b->setCursor(Qt::PointingHandCursor);

    // ---- Configuration du tableau ----
    table->setColumnCount(9);
    table->setHorizontalHeaderLabels({"Participant", "E-mail", "Téléphone", "Équipe", "Compétence", "Compétition", "Statut", "Engagement", "Actions"});

    table->setColumnHidden(3, true);          // l'ID équipe n'est pas affiché (il reste visible dans les métiers : composition d'équipes, fiche)
    QHeaderView *h = table->horizontalHeader();
    h->setSectionResizeMode(QHeaderView::Interactive);
    h->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    h->setSectionResizeMode(1, QHeaderView::Stretch);
    h->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    h->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    h->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    h->setSectionResizeMode(5, QHeaderView::ResizeToContents);
    h->setMinimumSectionSize(40);
    h->setSectionResizeMode(6, QHeaderView::Fixed);
    table->setColumnWidth(6, 96);
    h->setSectionResizeMode(7, QHeaderView::Fixed);
    table->setColumnWidth(7, 108);
    h->setSectionResizeMode(8, QHeaderView::Fixed);
    table->setColumnWidth(8, 96);
    h->setMinimumSectionSize(40);
    table->setMinimumWidth(0);
    table->verticalHeader()->setVisible(false);
    table->verticalHeader()->setDefaultSectionSize(42);
    table->setShowGrid(false);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setFrameShape(QFrame::NoFrame);

    // ---- Boutons principaux ----
    connect(ui->addBtnPart, &QPushButton::clicked, this, &ModuleParticipants::onAjouterParticipantClicked);
    connect(ui->btnPdfPart, &QPushButton::clicked, ui->btnAction6Part, &QPushButton::click);      // bouton « Certificat » = même action que dans Actions rapides
    ui->btnExcelPart->setVisible(false);       // les e-mails se lancent depuis « Rappeler aux retardataires »
    ui->btnAction5Part->setVisible(false);       // (rapport de progression retiré des actions rapides)
    ui->btnAction6Part->setVisible(false);       // (le certificat est accessible par le bouton « Certificat » en haut ; ce bouton caché garde l'action)
    connect(ui->btnStatsDialogPart, &QPushButton::clicked, this, [this]() { statistiques(m_page); });

    // ---- Bouton « Équipes » (tableau des équipes) à côté de « Certificat » ----
    {
        QPushButton *btnEq = new QPushButton("🗂  Équipes", ui->btnPdfPart->parentWidget());
        btnEq->setStyleSheet(ui->btnPdfPart->styleSheet());
        btnEq->setCursor(Qt::PointingHandCursor);
        btnEq->setToolTip("Voir les équipes, leur effectif, et déplacer les participants");
        std::function<QBoxLayout *(QLayout *)> chercher = [&](QLayout *l) -> QBoxLayout * {
            if (!l) return nullptr;
            if (QBoxLayout *bl = qobject_cast<QBoxLayout *>(l)) if (bl->indexOf(ui->btnPdfPart) >= 0) return bl;
            for (int i = 0; i < l->count(); ++i)
                if (QBoxLayout *r = chercher(l->itemAt(i)->layout())) return r;
            return nullptr;
        };
        if (QBoxLayout *bl = chercher(ui->btnPdfPart->parentWidget()->layout()))
            bl->insertWidget(bl->indexOf(ui->btnPdfPart), btnEq);
        else btnEq->hide();
        connect(btnEq, &QPushButton::clicked, this, [this]() { if (tableauEquipes(m_page)) chargerDonneesSQL(); });
        Fx::soulever(btnEq, QColor(22, 163, 74), 2, 14, 3);
    }

    // ---- Animations au survol (la carte / le bouton « se soulève » quand la souris passe dessus) ----
    for (QWidget *w : {ui->lblActifsPart->parentWidget(), ui->lblNouveauxPart->parentWidget(), ui->btnStatsDialogPart->parentWidget()})
        if (w && w != m_page) Fx::soulever(w, QColor(13, 27, 42), 4, 22, 6);
    Fx::cliquable(ui->lblActifsPart->parentWidget(), [this]() {
        afficherListeParticipants(m_page, "Participants actifs", "Tous les participants enregistrés dans la base", Participant::lister());
    }, "Cliquer pour voir la liste");
    Fx::cliquable(ui->lblNouveauxPart->parentWidget(), [this]() {
        QList<InfoParticipant> l;
        for (const InfoParticipant &i : Participant::lister())
            if (i.statut == "INSCRIT" || (i.dateInscription.isValid() && i.dateInscription.daysTo(QDate::currentDate()) <= 7 && i.statut != "INACTIF")) l << i;
        afficherListeParticipants(m_page, "Nouveaux inscrits", "Statut « Inscrit » ou inscrits depuis moins de 7 jours", l);
    }, "Cliquer pour voir la liste");
    for (QPushButton *b : {ui->btnAction1Part, ui->btnAction3Part, ui->btnAction4Part, ui->addBtnPart, ui->btnPdfPart, ui->btnStatsDialogPart})
        Fx::soulever(b, QColor(37, 99, 235), 2, 14, 3);

    // ---- Actions rapides (chacune exécute un vrai traitement métier) ----
    // 1) Affecter à une équipe : composition intelligente (métier 1) ou affectation manuelle
    connect(ui->btnAction1Part, &QPushButton::clicked, this, [this]() {
        bool modifie = false;
        const InfoParticipant *p = participantDeLigne(ligneSelectionnee());
        const int mode = choisirModeAffectation(m_page, p ? p->nomComplet() : QString());
        if (mode == 1)      modifie = compositionEquipes(m_page);
        else if (mode == 2) modifie = affecterManuellement(m_page, p ? p->id : QString());
        else if (mode == 3) modifie = tableauEquipes(m_page);
        else return;
        if (modifie) chargerDonneesSQL();
    });

    // 2) Rappeler aux retardataires : score d'engagement, relances, escalade (métier 2)
    connect(ui->btnAction3Part, &QPushButton::clicked, this, [this]() {
        if (relances(m_page)) {
            chargerDonneesSQL();
            alerteAutomatique(2);        // bilan d'engagement -> buzzer
        }
    });

    // 3) Valider statut projet : workflow Inscrit → Affecté → Validé
    connect(ui->btnAction4Part, &QPushButton::clicked, this, [this]() {
        const InfoParticipant *p = participantDeLigne(ligneSelectionnee());
        if (!p) {
            QMessageBox::information(m_page, "Valider statut", "Cliquez d'abord sur la ligne d'un participant dans le tableau.");
            return;
        }
        const InfoParticipant copie = *p;
        if (changerStatut(m_page, copie)) {
            chargerDonneesSQL();
            for (const InfoParticipant &q : m_liste)        // le participant vient-il de passer « Validé » ?
                if (q.id == copie.id && q.statut == "VALIDE" && copie.statut != "VALIDE") { alerteAutomatique(1); break; }
        }
    });

    // 4) Rapport de progression (PDF)
    connect(ui->btnAction5Part, &QPushButton::clicked, this, [this]() { rapportProgression(m_page); });

    // 5) Certificat de participation (PDF) : réservé aux participants « Validé »
    connect(ui->btnAction6Part, &QPushButton::clicked, this, [this]() {
        InfoParticipant choisi;
        if (choisirParticipant(m_page, "Certificat de participation", choisi, false, true) != ChoixExport::Fiche) return;
        if (choisi.statut != "VALIDE") {
            QMessageBox::warning(m_page, "Certificat de participation",
                QString("%1 n'a pas le statut « Validé » (statut actuel : %2).\n\n"
                        "Validez d'abord le participant avec « Valider statut projet » (il faut une équipe d'au moins %3 membres).")
                    .arg(choisi.nomComplet(), Metier::libelleStatut(choisi.statut)).arg(kMinEquipe));
            return;
        }
        const QString nomFichier = (choisi.nom + "_" + choisi.prenom).simplified().replace(' ', '_');
        const QString fichier = QFileDialog::getSaveFileName(m_page, "Enregistrer le certificat",
                                    desktop() + "/certificat_" + nomFichier + ".pdf", "Documents PDF (*.pdf)");
        if (fichier.isEmpty()) return;
        if (genererCertificatModele(choisi, fichier)) {
            Participant::journaliser(choisi.id, "CERTIFICAT");
            QMessageBox::information(m_page, "Succès", QString("Certificat de %1 généré avec succès !").arg(choisi.nomComplet()));
            QDesktopServices::openUrl(QUrl::fromLocalFile(fichier));
        } else {
            QMessageBox::critical(m_page, "Erreur", "Impossible de créer le fichier PDF.");
        }
    });

    // ---- Recherche (nom, prénom, e-mail, téléphone, équipe) : filtrage SQL ----
    connect(ui->searchBoxPart, &QLineEdit::textChanged, this, [this](const QString &) {
        currentPage = 1;
        chargerDonneesSQL();
    });

    // ---- Tri : l'utilisateur choisit le critère dans la liste ----
    connect(ui->comboTriPart, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        currentPage = 1;
        chargerDonneesSQL();
    });

    chargerDonneesSQL();
}

// ======================= Export PDF =======================
// 1) fenêtre : choisir un participant existant (ou toute la liste)
// 2) PDF : fiche complète du participant (contact, équipe, profil, engagement, historique)
void ModuleParticipants::exporterPdf()
{
    InfoParticipant choisi;
    const ChoixExport choix = choisirParticipant(m_page, "Exporter en PDF", choisi);
    if (choix == ChoixExport::Annule) return;

    if (choix == ChoixExport::Fiche) {
        QString nomFichier = (choisi.nom + "_" + choisi.prenom).simplified().replace(' ', '_');
        const QString fichier = QFileDialog::getSaveFileName(m_page, "Exporter la fiche en PDF",
                                    desktop() + "/fiche_" + nomFichier + ".pdf", "Documents PDF (*.pdf)");
        if (fichier.isEmpty()) return;
        imprimerHtml(htmlFiche(choisi), fichier, QPageLayout::Portrait, 112);
        QMessageBox::information(m_page, "Succès", QString("Fiche PDF de %1 exportée avec succès !").arg(choisi.nomComplet()));
        return;
    }

    // ---- Liste complète (participants affichés) ----
    const QString fichier = QFileDialog::getSaveFileName(m_page, "Exporter la liste en PDF", desktop() + "/participants.pdf", "Documents PDF (*.pdf)");
    if (fichier.isEmpty()) return;

    int avecEquipe = 0, valides = 0;
    double somme = 0;
    for (const InfoParticipant &p : m_liste) {
        if (p.aEquipe()) avecEquipe++;
        if (p.statut == "VALIDE") valides++;
        somme += Metier::calculerEngagement(p).score;
    }
    const int total = m_liste.size();

    QString html = QString("<html><head><style>") +
                   "body { font-family: Helvetica, Arial, sans-serif; color: #0f172a; }"
                   "h1 { color: #0d1b2a; font-size: 22px; margin: 8px 0 2px 0; }"
                   "p { color: #475569; font-size: 11px; }"
                   "table { width: 100%; border-collapse: collapse; }"
                   "th { background-color: #0d1b2a; color: #ffffff; font-size: 12px; padding: 9px; text-align: left; border: 1px solid #0d1b2a; }"
                   "td { font-size: 11px; padding: 8px; border: 1px solid #cbd5e1; }"
                   "</style></head><body>";
    html += "<table width='100%'><tr><td bgcolor='#0d1b2a' align='center' style='border:1px solid #0d1b2a;'><img src='data:image/png;base64," +
            logoBase64() + "' width='180' height='49'/></td></tr></table>";
    html += "<h1>Liste officielle des participants</h1>";
    html += QString("<p>%1 participant(s) · %2 avec équipe · %3 validé(s) · engagement moyen %4 / 100</p>")
                .arg(total).arg(avecEquipe).arg(valides).arg(total > 0 ? QString::number(somme / total, 'f', 0) : QString("0"));
    html += "<table width='100%'><tr><th>Nom</th><th>Prénom</th><th>E-mail</th><th>Téléphone</th><th>Équipe</th><th>Statut</th><th>Engagement</th></tr>";
    for (const InfoParticipant &p : m_liste) {
        const Metier::Engagement e = Metier::calculerEngagement(p);
        html += QString("<tr><td>%1</td><td>%2</td><td>%3</td><td>%4</td><td>%5</td><td>%6</td><td>%7 / 100 (%8)</td></tr>")
                    .arg(p.nom.toHtmlEscaped(), p.prenom.toHtmlEscaped(), p.email.toHtmlEscaped(), p.telephone,
                         p.aEquipe() ? QString::number(p.idEquipe) : QString("-"),
                         Metier::libelleStatut(p.statut))
                    .arg(e.score).arg(e.categorie);
    }
    html += "</table><p>HackTime Platform © 2026 - Tous droits réservés</p></body></html>";

    imprimerHtml(html, fichier, QPageLayout::Landscape, 96);
    QMessageBox::information(m_page, "Succès", "Fichier PDF exporté avec succès !");
}

// ======================= Export Excel (.xlsx) =======================
void ModuleParticipants::exporterExcel()
{
    InfoParticipant choisi;
    const ChoixExport choix = choisirParticipant(m_page, "Exporter en Excel", choisi);
    if (choix == ChoixExport::Annule) return;

    QList<FeuilleXlsx> feuilles;
    QString fichier;

    if (choix == ChoixExport::Fiche) {
        QString nomFichier = (choisi.nom + "_" + choisi.prenom).simplified().replace(' ', '_');
        fichier = QFileDialog::getSaveFileName(m_page, "Exporter la fiche en Excel",
                      desktop() + "/fiche_" + nomFichier + ".xlsx", "Classeur Excel (*.xlsx)");
        if (fichier.isEmpty()) return;
        feuilles = feuillesFiche(choisi);
    } else {
        fichier = QFileDialog::getSaveFileName(m_page, "Exporter la liste en Excel", desktop() + "/participants.xlsx", "Classeur Excel (*.xlsx)");
        if (fichier.isEmpty()) return;

        FeuilleXlsx feuille;
        feuille.nom = "Participants";
        feuille.largeurs = {18, 18, 30, 14, 20, 14, 10, 12, 10, 14, 16};
        feuille.lignes.append(QVariantList() << "Nom" << "Prénom" << "E-mail" << "Téléphone" << "Compétence" << "Niveau"
                                             << "Équipe" << "Statut" << "Score" << "Engagement" << "Date inscription");
        for (const InfoParticipant &p : m_liste) {
            const Metier::Engagement e = Metier::calculerEngagement(p);
            feuille.lignes.append(QVariantList() << p.nom << p.prenom << p.email << p.telephone
                                                 << nomCompetenceAffiche(p) << Metier::libelleNiveau(p.niveau)
                                                 << (p.aEquipe() ? QVariant(p.idEquipe) : QVariant(QString("-")))
                                                 << Metier::libelleStatut(p.statut)
                                                 << e.score << e.categorie << dateTexte(p.dateInscription));
        }
        feuilles = {feuille};
    }

    QString erreur;
    if (ecrireXlsx(fichier, feuilles, &erreur))
        QMessageBox::information(m_page, "Succès", "Fichier Excel (.xlsx) exporté avec succès !");
    else
        QMessageBox::critical(m_page, "Erreur", "Échec de l'export Excel : " + erreur);
}

void ModuleParticipants::showPage(int page)
{
    if (!table) return;

    int totalRows = table->rowCount();
    int totalPages = (totalRows + itemsPerPage - 1) / itemsPerPage;
    if (totalPages == 0) totalPages = 1;

    if (page < 1) page = 1;
    if (page > totalPages) page = totalPages;

    currentPage = page;

    int startRow = (currentPage - 1) * itemsPerPage;
    int endRow = startRow + itemsPerPage;

    for (int i = 0; i < totalRows; ++i) {
        if (i >= startRow && i < endRow) {
            table->setRowHidden(i, false);
        } else {
            table->setRowHidden(i, true);
        }
    }

    updatePagination();
}

void ModuleParticipants::updatePagination()
{
    if (!paginationLayout) return;

    QLayoutItem *child;
    while ((child = paginationLayout->takeAt(0)) != nullptr) {
        if (child->widget()) {
            delete child->widget();
        }
        delete child;
    }

    paginationLayout->addStretch();

    int totalRows = table ? table->rowCount() : 0;
    int totalPages = (totalRows + itemsPerPage - 1) / itemsPerPage;
    if (totalPages == 0) totalPages = 1;

    QPushButton *btnPrev = new QPushButton("<");
    btnPrev->setCursor(Qt::PointingHandCursor);
    btnPrev->setObjectName("pageBtn");
    btnPrev->setEnabled(currentPage > 1);
    connect(btnPrev, &QPushButton::clicked, this, &ModuleParticipants::onPrevPageClicked);
    paginationLayout->addWidget(btnPrev);

    for (int i = 1; i <= totalPages; ++i) {
        QPushButton *btn = new QPushButton(QString::number(i));
        btn->setCursor(Qt::PointingHandCursor);

        if (i == currentPage) {
            btn->setObjectName("pageActive");
        } else {
            btn->setObjectName("pageBtn");
        }

        connect(btn, &QPushButton::clicked, this, &ModuleParticipants::onPageClicked);
        paginationLayout->addWidget(btn);
    }

    QPushButton *btnNext = new QPushButton(">");
    btnNext->setCursor(Qt::PointingHandCursor);
    btnNext->setObjectName("pageBtn");
    btnNext->setEnabled(currentPage < totalPages);
    connect(btnNext, &QPushButton::clicked, this, &ModuleParticipants::onNextPageClicked);
    paginationLayout->addWidget(btnNext);

    applyStyleSheet();
}

void ModuleParticipants::onPageClicked()
{
    QPushButton *clickedBtn = qobject_cast<QPushButton*>(sender());
    if (!clickedBtn) return;

    bool ok;
    int page = clickedBtn->text().toInt(&ok);
    if (ok) {
        showPage(page);
    }
}

void ModuleParticipants::onPrevPageClicked()
{
    if (currentPage > 1) {
        showPage(currentPage - 1);
    }
}

void ModuleParticipants::onNextPageClicked()
{
    int totalRows = table ? table->rowCount() : 0;
    int totalPages = (totalRows + itemsPerPage - 1) / itemsPerPage;
    if (currentPage < totalPages) {
        showPage(currentPage + 1);
    }
}

void ModuleParticipants::onAjouterParticipantClicked()
{
    InfoParticipant vide;
    QString idAjoute;
    const bool ajoute = afficherFormulaire(m_page, false, vide, [this, &idAjoute](const InfoParticipant &p, QString &erreur) {
        Participant part;
        const bool ok = part.ajouter(p.id, p.nom, p.prenom, p.email, p.telephone,
                                     p.aEquipe() ? QString::number(p.idEquipe) : QString(),
                                     p.competence, p.niveau, p.competition);
        if (!ok) erreur = part.derniereErreur();
        else idAjoute = p.id;
        return ok;
    });
    if (ajoute) {
        nouveauxInscritsCount++;
        QString infoEquipe;                                          // placement automatique selon la compétence
        Participant::affecterAutomatiquement(idAjoute, &infoEquipe);
        QMessageBox::information(m_page, "Affectation automatique", infoEquipe);
        chargerDonneesSQL();
        alerteAutomatique(0);            // nouveau participant -> 1 bip court
    }
}

void ModuleParticipants::onModifierParticipantClicked(int row)
{
    const InfoParticipant *p = participantDeLigne(row);
    if (!p) return;
    const InfoParticipant courant = *p;

    const bool modifie = afficherFormulaire(m_page, true, courant, [](const InfoParticipant &n, QString &erreur) {
        Participant part;
        const bool ok = part.modifier(n.id, n.nom, n.prenom, n.email, n.telephone,
                                      n.aEquipe() ? QString::number(n.idEquipe) : QString(),
                                      n.competence, n.niveau, n.competition);
        if (!ok) erreur = part.derniereErreur();
        return ok;
    });
    if (modifie) chargerDonneesSQL();
}

void ModuleParticipants::onVoirParticipantClicked(int row)
{
    const InfoParticipant *p = participantDeLigne(row);
    if (!p) return;
    const Metier::Engagement e = Metier::calculerEngagement(*p);

    QString details = QString("<b>Nom:</b> %1<br>"
                              "<b>Prénom:</b> %2<br>"
                              "<b>Email:</b> %3<br>"
                              "<b>Téléphone:</b> %4<br>"
                              "<b>Équipe:</b> %5<br>"
                              "<b>Compétence:</b> %6 (%7)<br>"
                              "<b>Statut:</b> %8<br>"
                              "<b>Inscrit le:</b> %9<br>"
                              "<b>Engagement:</b> %10 / 100 - %11")
                          .arg(p->nom, p->prenom, p->email, p->telephone,
                               p->aEquipe() ? nomsEquipesExistantes(Participant::lister()).value(p->idEquipe, "Équipe") : QString("-"),
                               p->competence.isEmpty() ? QString("-") : Metier::libelleCompetence(p->competence),
                               Metier::libelleNiveau(p->niveau), Metier::libelleStatut(p->statut))
                          .arg(p->dateInscription.isValid() ? p->dateInscription.toString("dd/MM/yyyy") : QString("-"))
                          .arg(e.score).arg(e.categorie);

    QMessageBox::information(m_page, "Détails du Participant", details);
}

void ModuleParticipants::onSupprimerParticipantClicked(int row)
{
    if (!table || row < 0 || row >= table->rowCount()) return;

    QString id = table->item(row, 0) ? table->item(row, 0)->data(Qt::UserRole).toString() : "";
    QString nom = table->item(row, 0) ? table->item(row, 0)->text() : "";

    QMessageBox::StandardButton reply;
    reply = QMessageBox::question(m_page, "Confirmation",
                                  QString("Voulez-vous vraiment supprimer %1 ?").arg(nom),
                                  QMessageBox::Yes | QMessageBox::No);

    if (reply == QMessageBox::Yes) {
        Participant p;
        if (p.supprimer(id)) {
            chargerDonneesSQL();
            showPage(currentPage);
            QMessageBox::information(m_page, "Supprimé", "Participant supprimé avec succès de la base SQL !");
        } else {
            QMessageBox::critical(m_page, "Erreur", "Echec de suppression !");
        }
    }
}


// ======================================================================
//  Construction du module (appelé par HackTime::initParticipant)
// ======================================================================
ModuleParticipants::ModuleParticipants(Ui::HackTime *interface, QWidget *fenetre)
    : QObject(fenetre)
    , ui(interface)
    , m_page(interface->pageParticipants)
{
    Q_UNUSED(fenetre);
    Participant::assurerSchema();   // ajoute les colonnes / la table d'historique si besoin
    applyStyleSheet();
    setupCustomUi();
    creerCarteAlerte();
    m_page->installEventFilter(this);   // rafraîchit la liste à chaque ouverture de la page
}

bool ModuleParticipants::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_page && event->type() == QEvent::Show) {
        emit portSerieDemande();            // libère le port tenu par la borne des compétitions
        if (alerte) alerte->connecter();    // scénario Arduino : (re)connexion du buzzer à l'ouverture
        chargerDonneesSQL();
    }
    return QObject::eventFilter(watched, event);
}

void ModuleParticipants::applyStyleSheet()
{
    // Style des boutons de pagination (créés dynamiquement) et des boîtes de message du module.
    // La feuille de style de la page (hacktime.ui) est conservée.
    if (m_styleBase.isNull()) m_styleBase = m_page->styleSheet();
    m_page->setStyleSheet(m_styleBase +
        "\nQPushButton#pageBtn { background-color: #f1f5f9; border: 1px solid #e2e8f0; border-radius: 6px; padding: 5px 10px; color: #475569; }"
        "\nQPushButton#pageBtn:disabled { background-color: #f8fafc; color: #cbd5e1; border-color: #f1f5f9; }"
        "\nQPushButton#pageActive { background-color: #2563eb; color: white; border-radius: 6px; padding: 5px 10px; font-weight: bold; border: none; }"
        "\nQMessageBox, QInputDialog { background-color: #ffffff; }"
        "\nQMessageBox QLabel, QInputDialog QLabel { color: #0f172a; font-size: 13px; }"
        "\nQMessageBox QPushButton, QInputDialog QPushButton { background-color: #2563eb; color: #ffffff; border: none; border-radius: 6px; padding: 7px 18px; min-width: 72px; font-weight: bold; }"
        "\nQMessageBox QPushButton:hover, QInputDialog QPushButton:hover { background-color: #1d4ed8; }"
        "\nQInputDialog QLineEdit, QInputDialog QSpinBox, QInputDialog QComboBox { border: 1px solid #cbd5e1; border-radius: 6px; padding: 6px; background: #ffffff; color: #0f172a; }");
}


// =====================================================================
// === DEMI-SCÉNARIO ARDUINO : ALERTE SONORE D'ENGAGEMENT (output) =====
// =====================================================================
//  Qt -> Arduino uniquement. Les données viennent d'Oracle (Participant::bilanEngagement()),
//  le BUZZER joue le son qui correspond (voir participantalerte.h).

void ModuleParticipants::creerCarteAlerte()
{
    // un seul buzzer (D8) : AlerteSonore gère la liaison série, la sonnerie lui envoie D / F / T
    alerte = new AlerteSonore(this);
    alerte->connecter();
    sonnerie = new SonnerieCompetitions(alerte, this);
    sonnerie->chargerPlanning();

    QFrame *carte = new QFrame(m_page);
    carte->setObjectName("carteAlertePart");
    carte->setStyleSheet("QFrame#carteAlertePart { background: #f8fafc; border: 1px solid #e2e8f0; border-radius: 8px; }"
                         "QFrame#carteAlertePart QLabel { background: transparent; border: none; }");
    QVBoxLayout *v = new QVBoxLayout(carte);
    v->setContentsMargins(10, 8, 10, 8);
    v->setSpacing(4);

    QLabel *titre = new QLabel("🔔  Sonnerie des compétitions (Arduino)", carte);
    titre->setStyleSheet("font-size: 12px; font-weight: bold; color: #0f172a;");
    lblAlerteEtat = new QLabel(carte);
    lblAlerteEtat->setStyleSheet("font-size: 11px;");
    lblAlerteBilan = new QLabel(carte);                 // mini chronomètre
    lblAlerteBilan->setStyleSheet("font-size: 12px; font-weight: bold; color: #1d4ed8;");
    lblAlerteBilan->setWordWrap(true);
    lblAlerteMessage = new QLabel("Dernière sonnerie : aucune", carte);
    lblAlerteMessage->setStyleSheet("font-size: 11px; color: #64748b;");
    lblAlerteMessage->setWordWrap(true);

    QPushButton *bouton = new QPushButton("⏱  Chronomètre et planning", carte);
    bouton->setCursor(Qt::PointingHandCursor);
    bouton->setMinimumHeight(36);
    bouton->setToolTip("Planning des compétitions (Oracle), compte à rebours, test 5 s / 10 s");
    bouton->setStyleSheet("QPushButton { background-color: #ffffff; border: 1px solid #e2e8f0; padding: 8px 10px; border-radius: 8px;"
                          " text-align: left; color: #334155; font-size: 12px; font-weight: 500; }"
                          "QPushButton:hover { background-color: #f1f5f9; border-color: #cbd5e1; }");
    connect(bouton, &QPushButton::clicked, this, [this]() { ouvrirSonnerie(); });

    v->addWidget(titre);
    v->addWidget(lblAlerteEtat);
    v->addWidget(lblAlerteBilan);
    v->addWidget(lblAlerteMessage);
    v->addWidget(bouton);

    connect(sonnerie, &SonnerieCompetitions::tic, this, [this]() { majCarteAlerte(); });
    connect(sonnerie, &SonnerieCompetitions::sonnerie, this, [this](bool d, const QString &txt) {
        lblAlerteMessage->setText((d ? "🔔 " : "🔕 ") + txt);
    });

    // on place la carte dans « Actions rapides », avant le ressort final
    if (QVBoxLayout *vl = qobject_cast<QVBoxLayout *>(ui->actionsCardPart->layout()))
        vl->insertWidget(qMax(0, vl->count() - 1), carte);
    majCarteAlerte();
}

void ModuleParticipants::majCarteAlerte()
{
    if (!alerte || !lblAlerteEtat) return;
    const bool ok = alerte->estConnecte();
    lblAlerteEtat->setText((ok ? "● " : "○ ") + alerte->etat());
    lblAlerteEtat->setStyleSheet(QString("font-size: 11px; color: %1;").arg(ok ? "#15803d" : "#94a3b8"));
    if (sonnerie && lblAlerteBilan) {
        const EtatChrono e = sonnerie->etat();
        lblAlerteBilan->setText(e.type == EtatChrono::Aucun ? QString("Aucun créneau à venir")
            : QString("%1 %2\n%3").arg(e.type == EtatChrono::EnCours ? "Fin dans" : "Début dans",
                  SonnerieCompetitions::formater(e.secondes), e.creneau.competition + " – " + e.creneau.activite));
    }
}

void ModuleParticipants::ouvrirSonnerie()
{
    if (!sonnerie) return;
    sonnerie->chargerPlanning();
    FenetreSonnerie dlg(sonnerie, m_page);
    dlg.exec();
}

// Bilan lu dans Oracle -> son (Risque > Surveiller > Normal)
void ModuleParticipants::alerteEngagement()
{
    if (!alerte) return;
    const BilanEngagement b = Participant::bilanEngagement();
    const NiveauAlerte a = AlerteSonore::niveauDuBilan(b);
    alerte->jouer(a);

    const char *couleur = (a == NiveauAlerte::Risque) ? "#b91c1c" : (a == NiveauAlerte::Surveiller ? "#b45309" : "#15803d");
    lblAlerteBilan->setText(b.resume);
    lblAlerteBilan->setStyleSheet(QString("font-size: 11px; font-weight: bold; color: %1;").arg(couleur));
    lblAlerteMessage->setText(QString("Son joué : %1").arg(AlerteSonore::libelle(a)));
    majCarteAlerte();
}

// type : 0 = nouveau participant ajouté, 1 = participant validé, 2 = relances envoyées (bilan complet)
void ModuleParticipants::alerteAutomatique(int type)
{
    if (!alerte || !chkSonAuto || !chkSonAuto->isChecked()) return;
    if (type == 2) { alerteEngagement(); return; }
    const NiveauAlerte a = (type == 0) ? NiveauAlerte::Nouveau : NiveauAlerte::Valide;
    alerte->jouer(a);
    lblAlerteMessage->setText(QString("Son joué : %1").arg(AlerteSonore::libelle(a)));
    majCarteAlerte();
}
