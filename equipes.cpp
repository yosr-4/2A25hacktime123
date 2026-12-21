#include "equipes.h"
#include "porteaccueil.h"
#include <QFile>
#include <QTextStream>
#include <QRegularExpressionValidator>
#include <QSqlRecord>
#include <QMap>
#include <QPainterPath>
#include <QString>
#include <QMainWindow>
#include <QWidget>
#include <QLabel>
#include <QProgressBar>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QDialog>
#include <QFormLayout>
#include <QLineEdit>
#include <QComboBox>
#include <QPushButton>
#include <QFrame>
#include <QPainter>
#include <QPolygonF>
#include <QPaintEvent>
#include <QPixmap>
#include <QGraphicsOpacityEffect>
#include <QPropertyAnimation>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QDate>
#include <QRegularExpression>
#include <QVariant>
#include <QStringList>
#include <QDebug>
#include <QDateTime>
#include <QTimer>
#include <QHeaderView>
#include <QVBoxLayout>
#include <QAbstractItemView>
#include <algorithm>
#include <QTextEdit>
#include <QTextBrowser>
#include <QLabel>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QInputDialog>
#include <QDialogButtonBox>
#include <QSpinBox>
#include <QScrollArea>
#include <QGridLayout>
#include <QVector>

namespace {
// Coordonnées approximatives des chefs-lieux des 24 gouvernorats tunisiens.
static const QList<QPair<QString, QPair<double, double>>> villesTunisie = {
    {"Tunis", {36.8065, 10.1815}}, {"Ariana", {36.8625, 10.1956}},
    {"Ben Arous", {36.7531, 10.2189}}, {"Manouba", {36.8080, 10.0972}},
    {"Nabeul", {36.4513, 10.7357}}, {"Zaghouan", {36.4029, 10.1429}},
    {"Bizerte", {37.2744, 9.8739}}, {"Béja", {36.7256, 9.1817}},
    {"Jendouba", {36.5011, 8.7802}},
    {"Le Kef", {36.1742, 8.7049}}, {"Siliana", {36.0849, 9.3708}},
    {"Sousse", {35.8256, 10.63699}}, {"Monastir", {35.7770, 10.8262}},
    {"Mahdia", {35.5047, 11.0622}}, {"Sfax", {34.7406, 10.7603}},
    {"Kairouan", {35.6781, 10.0963}}, {"Kasserine", {35.1676, 8.8365}},
    {"Sidi Bouzid", {35.0382, 9.4849}}, {"Gabès", {33.8815, 10.0982}},
    {"Medenine", {33.3549, 10.5055}}, {"Tataouine", {32.9297, 10.4518}},
    {"Gafsa", {34.4250, 8.7842}}, {"Tozeur", {33.9197, 8.1335}},
    {"Kebili", {33.7044, 8.9690}}
};

void remplirComboVilles(QComboBox *combo, const QString &villeActuelle = QString()) {
    combo->clear();
    combo->addItem("Choisir une ville", QVariant());
    for (const auto &v : villesTunisie) {
        QVariantMap coords;
        coords["latitude"] = v.second.first;
        coords["longitude"] = v.second.second;
        combo->addItem(v.first, coords);
    }
    int index = combo->findText(villeActuelle, Qt::MatchFixedString);
    combo->setCurrentIndex(index >= 0 ? index : 0);
}

// Lieu (adresse / localisation) d'une compétition : c'est là que les équipes sont accueillies.
// La table COMPETITION n'est pas modifiée : le lieu est lu dans la table LIEU_COMPETITION
// (ID_COMPETITION, ADRESSE, VILLE, LATITUDE, LONGITUDE). Si la table COMPETITION possède déjà
// de telles colonnes, elles sont aussi utilisées.
QList<LieuCompetition> chargerLieuxCompetitions()
{
    QList<LieuCompetition> res;
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isValid() || !db.isOpen()) return res;

    QSqlQuery q(db);
    if (!q.exec("SELECT * FROM COMPETITION ORDER BY ID_COMPETITION")) {
        qDebug() << "Erreur lecture COMPETITION :" << q.lastError().text();
        return res;
    }
    const QSqlRecord rec = q.record();
    auto trouver = [&](const QStringList &noms) {
        for (const QString &n : noms) {
            const int i = rec.indexOf(n);
            if (i >= 0) return i;
        }
        return -1;
    };
    const int cId   = trouver({"ID_COMPETITION"});
    const int cNom  = trouver({"NOM"});
    const int cAdr  = trouver({"ADRESSE", "LIEU", "LOCALISATION"});
    const int cVil  = trouver({"VILLE"});
    const int cLat  = trouver({"LATITUDE"});
    const int cLon  = trouver({"LONGITUDE"});
    const int cDate = trouver({"DATE_DEBUT"});

    while (q.next()) {
        LieuCompetition l;
        l.id = cId >= 0 ? q.value(cId).toInt() : 0;
        l.nom = cNom >= 0 ? q.value(cNom).toString().trimmed() : QString::number(l.id);
        l.adresse = cAdr >= 0 ? q.value(cAdr).toString().trimmed() : QString();
        l.ville = cVil >= 0 ? q.value(cVil).toString().trimmed() : QString();
        if (cDate >= 0) l.date = q.value(cDate).toDate().toString("dd/MM/yyyy");
        if (cLat >= 0 && cLon >= 0 && !q.value(cLat).isNull() && !q.value(cLon).isNull()) {
            l.lat = q.value(cLat).toDouble();
            l.lon = q.value(cLon).toDouble();
        }
        res.append(l);
    }

    // Table dédiée au lieu des compétitions (prioritaire). Absente => on ignore sans erreur.
    QSqlQuery ql(db);
    if (ql.exec("SELECT ID_COMPETITION, ADRESSE, VILLE, LATITUDE, LONGITUDE FROM LIEU_COMPETITION")) {
        while (ql.next()) {
            const int id = ql.value(0).toInt();
            for (LieuCompetition &l : res) {
                if (l.id != id) continue;
                l.adresse = ql.value(1).toString().trimmed();
                l.ville = ql.value(2).toString().trimmed();
                if (!ql.value(3).isNull() && !ql.value(4).isNull()) {
                    l.lat = ql.value(3).toDouble();
                    l.lon = ql.value(4).toDouble();
                }
                break;
            }
        }
    } else {
        qDebug() << "Table LIEU_COMPETITION indisponible :" << ql.lastError().text();
    }

    // Position : coordonnées exactes, sinon ville (colonne ou trouvée dans l'adresse).
    for (LieuCompetition &l : res) {
        l.localisee = (l.lat != 0.0 || l.lon != 0.0);
        if (l.localisee) continue;
        for (const auto &v : villesTunisie) {
            const bool parVille = !l.ville.isEmpty() && v.first.compare(l.ville, Qt::CaseInsensitive) == 0;
            const bool parAdresse = !l.adresse.isEmpty() && l.adresse.contains(v.first, Qt::CaseInsensitive);
            if (parVille || parAdresse) {
                l.lat = v.second.first;
                l.lon = v.second.second;
                l.localisee = true;
                if (l.ville.isEmpty()) l.ville = v.first;
                break;
            }
        }
    }
    return res;
}

bool nomValide(const QString &value) {
    static const QRegularExpression re(QStringLiteral("^[\\p{L}]+(?:[ \'’-][\\p{L}]+)*$"), QRegularExpression::UseUnicodePropertiesOption);
    return re.match(value.trimmed()).hasMatch();
}
bool telephoneTunisienValide(const QString &value) {
    static const QRegularExpression re(QStringLiteral("^[2345789][0-9]{7}$"));
    return re.match(value.trimmed()).hasMatch();
}
bool emailValide(const QString &value) {
    const QString email = value.trimmed();
    // Adresse générale : partie locale contenant au moins une lettre,
    // domaine composé de labels valides (gmail.com, esprit.tn, hotmail.com, etc.).
    static const QRegularExpression re(
        QStringLiteral("^(?=[^@]*[A-Za-z])[A-Za-z0-9](?:[A-Za-z0-9._%+\\-]*[A-Za-z0-9])?@"
                       "[A-Za-z0-9](?:[A-Za-z0-9-]*[A-Za-z0-9])?"
                       "(?:\\.[A-Za-z]{2,})+$"));
    return !email.contains("..") && re.match(email).hasMatch();
}
}
#include <QResizeEvent>
#include <QFileDialog>
#include <QPdfWriter>
#include <QPageSize>
#include <QFontMetrics>
#include <QMouseEvent>
#include <QLineF>
#include <QToolTip>
#include <QToolTip>
#include <QWheelEvent>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QNetworkDiskCache>
#include <QStandardPaths>
#include <QHash>
#include <QSet>
#include <QPainterPath>
#include <QResizeEvent>
#include <QUrl>
#include <cmath>
#include <QCheckBox>
#include <QClipboard>
#include <QGuiApplication>


// Interface construite entièrement en C++ : aucun fichier Qt Designer requis.
namespace Ui {
class GestionEquipes {
public:
    QWidget *page = nullptr;
    QFrame *sidebar = nullptr;
    QLineEdit *lineEdit = nullptr;
    QComboBox *comboBoxCompetition = nullptr;
    QComboBox *comboBoxStatus = nullptr;
    QComboBox *comboBoxTrier = nullptr;
    QTableWidget *tableWidget = nullptr;
    QPushButton *btnAjouter = nullptr;
    QPushButton *btnStatistiques = nullptr;
    QPushButton *btnSmartAdvisor = nullptr;
    QPushButton *btnPrev = nullptr;
    QPushButton *btnNext = nullptr;
    QPushButton *btn1 = nullptr;
    QPushButton *btn2 = nullptr;
    QPushButton *btn3 = nullptr;
    QPushButton *btn4 = nullptr;
    QLabel *kpiTotal = nullptr;
    QLabel *kpiActives = nullptr;
    QLabel *kpiMembres = nullptr;
    QLabel *kpiIncompletes = nullptr;

    void setupUi(QMainWindow *window) {
        window->setWindowTitle("HackTime - Gestion des équipes");
        window->resize(1450, 850);
        window->setMinimumSize(0, 0);

        QWidget *central = new QWidget(window);
        central->setObjectName("centralWidget");
        central->setStyleSheet("QWidget#centralWidget{background:#F8FAFC;}");
        window->setCentralWidget(central);

        sidebar = new QFrame(central);
        sidebar->setObjectName("sidebar");
        sidebar->setGeometry(0, 0, 205, 850);
        sidebar->setStyleSheet("QFrame#sidebar{background:#0F172A;border:0;} QPushButton{color:#CBD5E1;background:transparent;border:0;text-align:left;padding:12px 18px;font-size:14px;min-height:40px;} QPushButton:hover{background:#1E293B;color:white;} QPushButton#navEquipes{background:#2563EB;color:white;font-weight:bold;border-radius:8px;}");
        const QStringList navNames = {"📊   Tableau de bord", "🏆   Compétitions", "👥   Équipes", "👤   Participants", "🛠   Atelier", "♟   Employés", "⚙   Paramètres"};
        int y = 190;
        for (int i=0;i<navNames.size();++i) {
            QPushButton *b = new QPushButton(navNames[i], sidebar);
            b->setGeometry(5, y, 195, 52);
            if (i==2) b->setObjectName("navEquipes");
            y += 68;
        }
        page = new QWidget(central);
        page->setObjectName("page");
        page->setGeometry(205, 0, 1240, 850);
        page->setStyleSheet("QWidget#page{background:#F8FAFC;}");

        QLabel *title = new QLabel("👥  Gestion des équipes", page);
        title->setGeometry(20, 30, 960, 90);
        title->setAlignment(Qt::AlignCenter);
        title->setStyleSheet("background:#EFF8FF;color:#172554;font-size:32px;font-weight:bold;border-radius:14px;");

        // KPI cards: visual hierarchy inspired by the competition dashboard.
        auto makeKpiCard = [this](const QString &icon, const QString &caption,
                                  const QString &accent, QLabel **valueLabel) {
            QFrame *card = new QFrame(this->page);
            card->setObjectName("kpiCard");
            card->setStyleSheet(QString(
                "QFrame#kpiCard{background:#FFFFFF;border:1px solid #E2E8F0;"
                "border-left:4px solid %1;border-radius:9px;}"
                "QLabel{border:0;background:transparent;}")
                .arg(accent));
            QLabel *iconLabel = new QLabel(icon, card);
            iconLabel->setGeometry(12, 11, 34, 34);
            iconLabel->setAlignment(Qt::AlignCenter);
            iconLabel->setStyleSheet(QString("background:%1;color:white;border-radius:8px;font-size:17px;").arg(accent));
            QLabel *captionLabel = new QLabel(caption, card);
            captionLabel->setGeometry(55, 9, 170, 20);
            captionLabel->setStyleSheet("color:#64748B;font-size:11px;font-weight:600;");
            *valueLabel = new QLabel("0", card);
            (*valueLabel)->setGeometry(55, 29, 170, 28);
            (*valueLabel)->setStyleSheet(QString("color:%1;font-size:22px;font-weight:800;").arg(accent));
            return card;
        };
        makeKpiCard("👥", "Total des équipes", "#2563EB", &kpiTotal);
        makeKpiCard("✓", "Équipes actives", "#10B981", &kpiActives);
        makeKpiCard("♟", "Membres inscrits", "#7C3AED", &kpiMembres);
        makeKpiCard("⚠", "Équipes incomplètes", "#F59E0B", &kpiIncompletes);

        QFrame *listFrame = new QFrame(page);
        listFrame->setObjectName("frame_5");
        listFrame->setGeometry(0, 210, 770, 441);
        listFrame->setStyleSheet("QFrame#frame_5{background:white;border:1px solid #DCE5F0;border-radius:8px;}");
        QLabel *listTitle = new QLabel("📋  Liste des équipes", listFrame);
        listTitle->setGeometry(12, 8, 250, 28);
        listTitle->setStyleSheet("font-size:17px;font-weight:bold;color:#0F172A;border:0;");

        lineEdit = new QLineEdit(page);
        lineEdit->setPlaceholderText("🔍  Rechercher une équipe...");
        lineEdit->setGeometry(10, 250, 190, 28);
        comboBoxCompetition = new QComboBox(page);
        comboBoxCompetition->setGeometry(205, 250, 155, 28);
        comboBoxStatus = new QComboBox(page);
        comboBoxStatus->addItems({"Tous", "Active", "En cours", "Incomplète", "Terminée"});
        comboBoxStatus->setGeometry(365, 250, 105, 28);
        comboBoxTrier = new QComboBox(page);
        comboBoxTrier->addItems({"Nom", "Date", "Statut"});
        comboBoxTrier->setGeometry(475, 250, 150, 28);

        tableWidget = new QTableWidget(page);
        tableWidget->setGeometry(10, 280, 750, 331);
        tableWidget->setStyleSheet("QTableWidget{background:white;border:1px solid #E2E8F0;gridline-color:#E2E8F0;color:#1E293B;} QHeaderView::section{background:#F8FAFC;color:#475569;padding:7px;border:0;font-weight:bold;}");

        btnAjouter = new QPushButton("Ajouter", page);
        btnStatistiques = new QPushButton("Statistiques", page);
        btnPrev = new QPushButton("<", page);
        btn1 = new QPushButton("1", page);
        btn2 = new QPushButton("2", page);
        btn3 = new QPushButton("3", page);
        btn4 = new QPushButton("4", page);
        btnNext = new QPushButton(">", page);
        QPushButton *pages[] = {btnPrev,btn1,btn2,btn3,btn4,btnNext};
        int px=610;
        for (QPushButton *b : pages) {
            b->setGeometry(px, 630, 25, 25); px += 25;
            b->setCursor(Qt::PointingHandCursor);
            b->setStyleSheet("QPushButton{background:#FFFFFF;color:#0F172A;border:1px solid #CBD5E1;border-radius:4px;padding:0;font-weight:600;}"
                             "QPushButton:hover{background:#DBEAFE;color:#1E3A8A;}");
        }
        btnAjouter->hide();
        btnStatistiques->hide();
    }
};
}


namespace {
class CourbeChartWidget : public QWidget {
    QVector<int> monthlyValues;
    QStringList monthLabels;
public:
    explicit CourbeChartWidget(QWidget *parent = nullptr) : QWidget(parent) {
        setObjectName("courbeChartEquipes");
        setMinimumHeight(150);
        monthlyValues = QVector<int>(6, 0);
        monthLabels = {"M-5", "M-4", "M-3", "M-2", "M-1", "Ce mois"};
    }
    void setData(const QVector<int> &values, const QStringList &labels) {
        monthlyValues = values;
        monthLabels = labels;
        update();
    }
protected:
    void paintEvent(QPaintEvent *event) override {
        Q_UNUSED(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.fillRect(rect(), QColor("#FFFFFF"));
        const int left = 30, right = width() - 12, top = 12, bottom = height() - 28;
        painter.setPen(QPen(QColor("#E2E8F0"), 1));
        for (int i=0;i<4;++i) {
            int y = top + i * (bottom-top) / 3;
            painter.drawLine(left, y, right, y);
        }
        if (monthlyValues.isEmpty()) return;
        int maximum = 1;
        for (int v : monthlyValues) maximum = qMax(maximum, v);
        painter.setPen(QColor("#64748B"));
        painter.setFont(QFont("Segoe UI", 7));
        painter.drawText(3, top+4, QString::number(maximum));
        painter.drawText(10, bottom, "0");
        QPolygonF points;
        const int n = monthlyValues.size();
        for (int i=0;i<n;++i) {
            qreal x = left + (n == 1 ? 0 : (right-left) * i / qreal(n-1));
            qreal y = bottom - (bottom-top) * monthlyValues[i] / qreal(maximum);
            points << QPointF(x,y);
            if (i < monthLabels.size()) painter.drawText(QRectF(x-24,bottom+5,48,18), Qt::AlignHCenter, monthLabels[i]);
        }
        painter.setPen(QPen(QColor("#2563EB"), 2.5));
        painter.drawPolyline(points);
        painter.setBrush(QColor("#2563EB"));
        painter.setPen(Qt::NoPen);
        for (const QPointF &pt : points) painter.drawEllipse(pt, 3.5, 3.5);
    }
};

class BarChartWidget : public QWidget {
    int activeCount;
    int incompleteCount;
public:
    BarChartWidget(int active, int incomplete, QWidget *parent = nullptr)
        : QWidget(parent), activeCount(active), incompleteCount(incomplete) {
        setObjectName("barChartEquipes");
        setMinimumHeight(120);
    }
    void setData(int active, int incomplete) {
        activeCount = active;
        incompleteCount = incomplete;
        update();
    }
protected:
    void paintEvent(QPaintEvent *event) override {
        Q_UNUSED(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);

        painter.fillRect(rect(), QColor("#FFFFFF"));

        painter.setPen(QPen(QColor("#CBD5E1"), 1));
        painter.drawLine(30, 95, width() - 20, 95);
        painter.drawLine(30, 15, 30, 95);

        painter.setPen(QColor("#64748B"));
        painter.setFont(QFont("Segoe UI", 8));
        painter.drawText(10, 20, "10");
        painter.drawText(15, 55, "5");
        painter.drawText(15, 95, "0");

        int maxVal = qMax(1, qMax(activeCount, incompleteCount));
        int h1 = (activeCount * 75) / maxVal;
        int h2 = (incompleteCount * 75) / maxVal;

        painter.setBrush(QColor("#10B981"));
        painter.setPen(Qt::NoPen);
        painter.drawRect(80, 95 - h1, 35, h1);

        painter.setBrush(QColor("#F59E0B"));
        painter.setPen(Qt::NoPen);
        painter.drawRect(180, 95 - h2, 35, h2);

        painter.setPen(QColor("#0F172A"));
        painter.setFont(QFont("Segoe UI", 9, QFont::Bold));
        painter.drawText(75, 112, "Actives");
        painter.drawText(165, 112, "Incomplètes");
        painter.setPen(QColor("#334155"));
        painter.drawText(88, qMax(12, 88 - h1), QString::number(activeCount));
        painter.drawText(188, qMax(12, 88 - h2), QString::number(incompleteCount));
    }
};



// Carte OpenStreetMap réelle, 100 % Qt Widgets (aucun Qt WebEngine requis, compatible MinGW).
// Les tuiles OSM (256x256) sont téléchargées avec QNetworkAccessManager puis mises en cache
// (mémoire + disque). Molette : zoom sur le curseur, glisser : déplacer, clic sur un
// marqueur : fiche de l'équipe.
class CarteEquipesWidget : public QWidget {
    struct Marqueur { QPointF position; int index; QColor couleur; };

    QList<Equipe> equipes;
    QList<LieuCompetition> lieux;
    QNetworkAccessManager *reseau = nullptr;
    QHash<quint64, QPixmap> cacheTuiles;
    QSet<quint64> enCours;
    QSet<quint64> echecs;
    int erreursReseau = 0;

    double centreLat = 36.8065;
    double centreLon = 10.1815;
    double zoom = 12.0;          // zoom affiché (fractionnaire, animé)
    double zoomCible = 12.0;     // zoom visé
    QPointF ancreEcran;          // point de l'écran qui reste fixe pendant le zoom
    double ancreLat = 0.0, ancreLon = 0.0;
    QTimer *timerZoom = nullptr;

    QPoint dernierPoint;
    QPoint pointPression;
    bool deplacement = false;
    int cumulMolette = 0;
    int idSelectionne = -1;
    QRectF rectPopup;
    QRectF rectFermer;

    QComboBox *comboVille = nullptr;
    QComboBox *comboStatut = nullptr;
    QPushButton *btnPlus = nullptr;
    QPushButton *btnMoins = nullptr;

    static constexpr double PI_ = 3.14159265358979323846;

    // ---- Projection Web Mercator (EPSG:3857) en pixels "monde" au niveau de zoom z ----
    static double taille(double z) { return 256.0 * std::pow(2.0, z); }
    static double mondeX(double lon, double z) {
        return (lon + 180.0) / 360.0 * taille(z);
    }
    static double mondeY(double lat, double z) {
        const double r = qBound(-85.0511, lat, 85.0511) * PI_ / 180.0;
        return (1.0 - std::log(std::tan(r) + 1.0 / std::cos(r)) / PI_) / 2.0 * taille(z);
    }
    static double lonDepuisX(double x, double z) {
        return x / taille(z) * 360.0 - 180.0;
    }
    static double latDepuisY(double y, double z) {
        const double n = PI_ * (1.0 - 2.0 * y / taille(z));
        return std::atan(std::sinh(n)) * 180.0 / PI_;
    }
    static quint64 cle(int z, int x, int y) {
        return (quint64(z) << 48) | (quint64(x) << 24) | quint64(y);
    }

    // Coin haut-gauche de la vue, en pixels monde (arrondi pour éviter les coutures entre tuiles).
    QPoint origine() const {
        return QPoint(int(std::floor(mondeX(centreLon, zoom) - width() / 2.0)),
                      int(std::floor(mondeY(centreLat, zoom) - height() / 2.0)));
    }
    QPointF versEcran(double lat, double lon) const {
        const QPoint o = origine();
        return QPointF(mondeX(lon, zoom) - o.x(), mondeY(lat, zoom) - o.y());
    }
    void definirCentrePixels(double cx, double cy, double z) {
        const double max = taille(z);
        cy = qBound(0.0, cy, max);
        centreLon = lonDepuisX(cx, z);
        centreLat = latDepuisY(cy, z);
    }
    void deplacer(int dx, int dy) {
        definirCentrePixels(mondeX(centreLon, zoom) - dx, mondeY(centreLat, zoom) - dy, zoom);
        update();
    }
    // Fixe le zoom (fractionnaire) en gardant le point d'ancrage immobile à l'écran.
    void appliquerZoom(double z) {
        zoom = z;
        definirCentrePixels(mondeX(ancreLon, zoom) - ancreEcran.x() + width() / 2.0,
                            mondeY(ancreLat, zoom) - ancreEcran.y() + height() / 2.0, zoom);
    }
    // Zoom animé (avant ET arrière) : on vise un niveau et on s'y glisse image par image.
    void zoomerVers(const QPointF &pt, double delta) {
        const double nouveau = qBound(5.0, zoomCible + delta, 18.0);
        if (qFuzzyCompare(nouveau, zoomCible)) return;
        const QPoint o = origine();
        ancreEcran = pt;
        ancreLon = lonDepuisX(o.x() + pt.x(), zoom);
        ancreLat = latDepuisY(o.y() + pt.y(), zoom);
        zoomCible = nouveau;
        echecs.clear();
        prechargerCible();
        if (timerZoom && !timerZoom->isActive()) timerZoom->start();
    }
    void etapeZoom() {
        const double ecart = zoomCible - zoom;
        if (std::abs(ecart) < 0.004) {
            appliquerZoom(zoomCible);
            timerZoom->stop();
        } else {
            appliquerZoom(zoom + ecart * 0.22);
        }
        update();
    }
    // Demande à l'avance les tuiles du niveau visé pour éviter les trous en dézoomant.
    void prechargerCible() {
        const int zt = qBound(0, int(std::floor(zoomCible)), 18);
        const double zc = zoomCible;
        const double cx = mondeX(ancreLon, zc) - ancreEcran.x() + width() / 2.0;
        const double cy = mondeY(ancreLat, zc) - ancreEcran.y() + height() / 2.0;
        const double f = std::pow(2.0, zc - zt);   // pixels écran par pixel de tuile
        const double x0 = (cx - width() / 2.0) / f, x1 = (cx + width() / 2.0) / f;
        const double y0 = (cy - height() / 2.0) / f, y1 = (cy + height() / 2.0) / f;
        const int n = 1 << zt;
        for (int ty = int(std::floor(y0 / 256.0)); ty <= int(std::floor(y1 / 256.0)); ++ty) {
            if (ty < 0 || ty >= n) continue;
            for (int tx = int(std::floor(x0 / 256.0)); tx <= int(std::floor(x1 / 256.0)); ++tx)
                demanderTuile(zt, ((tx % n) + n) % n, ty);
        }
    }
    void allerA(double lat, double lon, int z) {
        if (timerZoom) timerZoom->stop();
        zoom = zoomCible = qBound(5, z, 18);
        centreLat = lat;
        centreLon = lon;
        echecs.clear();
        update();
    }

    // ---- Tuiles ----
    void demanderTuile(int z, int x, int y) {
        const quint64 k = cle(z, x, y);
        if (cacheTuiles.contains(k) || enCours.contains(k) || echecs.contains(k)) return;
        enCours.insert(k);
        QNetworkRequest rq(QUrl(QString("https://tile.openstreetmap.org/%1/%2/%3.png").arg(z).arg(x).arg(y)));
        rq.setHeader(QNetworkRequest::UserAgentHeader, QString("HackTimeTeamConnect/1.0 (Qt)"));
        rq.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        rq.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::PreferCache);
        QNetworkReply *rep = reseau->get(rq);
        connect(rep, &QNetworkReply::finished, this, [this, rep, k]() {
            enCours.remove(k);
            if (rep->error() == QNetworkReply::NoError) {
                QPixmap pm;
                if (pm.loadFromData(rep->readAll())) {
                    if (cacheTuiles.size() > 700) {
                        // On garde les niveaux proches du zoom courant, on jette le reste.
                        const int zc = int(std::floor(zoom));
                        for (auto it2 = cacheTuiles.begin(); it2 != cacheTuiles.end();) {
                            const int zk = int(it2.key() >> 48);
                            if (std::abs(zk - zc) > 1) it2 = cacheTuiles.erase(it2); else ++it2;
                        }
                        if (cacheTuiles.size() > 700) cacheTuiles.clear();
                    }
                    cacheTuiles.insert(k, pm);
                    erreursReseau = 0;
                } else {
                    echecs.insert(k);
                }
            } else {
                echecs.insert(k);
                ++erreursReseau;
            }
            rep->deleteLater();
            update();
        });
    }
    void dessinerTuile(QPainter &p, int z, int x, int y, const QRectF &destF) {
        const QRect dest(int(std::floor(destF.left())), int(std::floor(destF.top())),
                         int(std::ceil(destF.right())) - int(std::floor(destF.left())),
                         int(std::ceil(destF.bottom())) - int(std::floor(destF.top())));
        const quint64 k = cle(z, x, y);
        auto it = cacheTuiles.constFind(k);
        if (it != cacheTuiles.constEnd()) {
            p.drawPixmap(dest, it.value());
            return;
        }
        demanderTuile(z, x, y);
        // En attendant : tuile parente (zoom inférieur) agrandie, pour ne jamais voir de trou.
        for (int d = 1; d <= 4 && z - d >= 0; ++d) {
            auto parent = cacheTuiles.constFind(cle(z - d, x >> d, y >> d));
            if (parent != cacheTuiles.constEnd()) {
                const int taille = 256 >> d;
                const int sx = (x - ((x >> d) << d)) * taille;
                const int sy = (y - ((y >> d) << d)) * taille;
                p.drawPixmap(dest, parent.value(), QRect(sx, sy, taille, taille));
                return;
            }
        }
        // Sinon : les 4 tuiles enfants (niveau supérieur) réduites, utile en dézoomant.
        if (z < 18) {
            const double moitie = dest.width() / 2.0;
            for (int dy = 0; dy < 2; ++dy)
                for (int dx = 0; dx < 2; ++dx) {
                    auto enfant = cacheTuiles.constFind(cle(z + 1, x * 2 + dx, y * 2 + dy));
                    if (enfant != cacheTuiles.constEnd())
                        p.drawPixmap(QRectF(dest.x() + dx * moitie, dest.y() + dy * moitie, moitie, moitie),
                                     enfant.value(), QRectF(0, 0, 256, 256));
                }
        }
    }

    // ---- Équipes / marqueurs ----
    static QColor couleurStatut(const QString &statut) {
        if (statut.contains("Active", Qt::CaseInsensitive)) return QColor("#10B981");
        if (statut.contains("cours", Qt::CaseInsensitive)) return QColor("#F59E0B");
        return QColor("#EF4444");
    }
    bool passeFiltre(const Equipe &eq) const {
        if (!comboStatut || comboStatut->currentIndex() <= 0) return true;
        const QString f = comboStatut->currentData().toString();
        return eq.statut.compare(f, Qt::CaseInsensitive) == 0;
    }
    // Les équipes accueillies sur le lieu d'une compétition (filtre de statut appliqué).
    QList<int> equipesDuLieu(int idCompetition) const {
        QList<int> res;
        for (int i = 0; i < equipes.size(); ++i)
            if (equipes[i].idCompetition == idCompetition && passeFiltre(equipes[i])) res.append(i);
        return res;
    }
    // Un marqueur par compétition localisée (lieu d'accueil des équipes).
    QList<Marqueur> marqueurs() const {
        QList<Marqueur> res;
        QHash<QString, int> compteur;
        for (int i = 0; i < lieux.size(); ++i) {
            const LieuCompetition &l = lieux[i];
            if (!l.localisee) continue;
            double lat = l.lat, lon = l.lon;
            // Deux compétitions au même endroit : on les décale légèrement pour rester cliquables.
            const QString cleCoord = QString::number(lat, 'f', 4) + "," + QString::number(lon, 'f', 4);
            const int n = compteur[cleCoord]++;
            if (n > 0) {
                const double angle = n * 2.39996323;
                const double rayon = 0.004 * std::sqrt(double(n));
                lat += rayon * std::sin(angle);
                lon += rayon * std::cos(angle) / std::cos(lat * PI_ / 180.0);
            }
            res.append({versEcran(lat, lon), i, QColor("#7C3AED")});
        }
        return res;
    }
    static qreal rayonPin(bool selection) { return selection ? 12.0 : 10.0; }
    QRectF zonePin(const QPointF &tip, bool selection) const {
        const qreal r = rayonPin(selection);
        return QRectF(tip.x() - r - 2, tip.y() - 3 * r - 2, 2 * r + 4, 3 * r + 4);
    }
    void dessinerPin(QPainter &p, const QPointF &tip, const QColor &c, bool selection) {
        const qreal r = rayonPin(selection);
        const QPointF centre(tip.x(), tip.y() - 2 * r);
        QPainterPath path;
        path.addEllipse(centre, r, r);
        QPolygonF tri;
        tri << QPointF(centre.x() - r * 0.8, centre.y() + r * 0.6)
            << tip
            << QPointF(centre.x() + r * 0.8, centre.y() + r * 0.6);
        QPainterPath triPath;
        triPath.addPolygon(tri);
        triPath.closeSubpath();
        path = path.united(triPath);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 55));
        p.drawEllipse(QPointF(tip.x(), tip.y()), r * 0.6, r * 0.25);
        p.setPen(QPen(Qt::white, 2));
        p.setBrush(c);
        p.drawPath(path);
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::white);
        p.drawEllipse(centre, r * 0.38, r * 0.38);
    }
    void dessinerPopup(QPainter &p, const Marqueur &m) {
        const LieuCompetition &l = lieux[m.index];
        const QList<int> eqs = equipesDuLieu(l.id);
        const int maxAffichees = 5;
        const int nbAff = qMin(maxAffichees, int(eqs.size()));
        const int w = 280, pad = 12;
        const int hauteur = pad * 2 + 24 + 17 * 3 + 10 + 18 + nbAff * 16 + (eqs.size() > maxAffichees ? 16 : 0)
                            + (eqs.isEmpty() ? 16 : 0);
        const qreal r = rayonPin(true);
        qreal x = qBound(8.0, m.position.x() - w / 2.0, double(width() - w - 8));
        qreal y = m.position.y() - 3 * r - 10 - hauteur;
        const bool dessus = y >= 8;
        if (!dessus) y = m.position.y() + 14;
        rectPopup = QRectF(x, y, w, hauteur);

        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 40));
        p.drawRoundedRect(rectPopup.translated(0, 2), 10, 10);
        p.setPen(QPen(QColor("#CBD5E1"), 1));
        p.setBrush(Qt::white);
        p.drawRoundedRect(rectPopup, 10, 10);
        const qreal ax = qBound(x + 16, m.position.x(), x + w - 16);
        QPolygonF fleche;
        if (dessus)
            fleche << QPointF(ax - 8, y + hauteur - 0.5) << QPointF(ax + 8, y + hauteur - 0.5) << QPointF(ax, y + hauteur + 8);
        else
            fleche << QPointF(ax - 8, y + 0.5) << QPointF(ax + 8, y + 0.5) << QPointF(ax, y - 8);
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::white);
        p.drawPolygon(fleche);

        rectFermer = QRectF(x + w - 28, y + 6, 22, 22);
        p.setPen(QColor("#64748B"));
        p.setFont(QFont("Segoe UI", 12, QFont::Bold));
        p.drawText(rectFermer, Qt::AlignCenter, QString::fromUtf8("×"));

        QFont titre("Segoe UI", 10, QFont::Bold);
        QFont corps("Segoe UI", 9);
        const int largeurTexte = w - 2 * pad;
        qreal ty = y + pad;
        p.setFont(titre);
        p.setPen(QColor("#0F172A"));
        p.drawText(QRectF(x + pad, ty, largeurTexte - 22, 20), Qt::AlignLeft | Qt::AlignVCenter,
                   QFontMetrics(titre).elidedText(QString::fromUtf8("🏆 ") + l.nom, Qt::ElideRight, largeurTexte - 24));
        ty += 24;
        p.setFont(corps);
        p.setPen(QColor("#334155"));
        const QFontMetrics fm(corps);
        const QStringList lignes = {
            QString::fromUtf8("Adresse : ") + (l.adresse.isEmpty() ? QString::fromUtf8("non renseignée") : l.adresse),
            "Ville : " + (l.ville.isEmpty() ? QString::fromUtf8("—") : l.ville),
            QString::fromUtf8("Lieu d'accueil de %1 équipe(s)").arg(eqs.size())
        };
        for (const QString &t : lignes) {
            p.drawText(QRectF(x + pad, ty, largeurTexte, 17), Qt::AlignLeft | Qt::AlignVCenter,
                       fm.elidedText(t, Qt::ElideRight, largeurTexte));
            ty += 17;
        }
        ty += 10;
        p.setFont(QFont("Segoe UI", 9, QFont::DemiBold));
        p.setPen(QColor("#6D28D9"));
        p.drawText(QRectF(x + pad, ty, largeurTexte, 18), Qt::AlignLeft | Qt::AlignVCenter,
                   QString::fromUtf8("Équipes accueillies :"));
        ty += 18;
        p.setFont(QFont("Segoe UI", 8));
        if (eqs.isEmpty()) {
            p.setPen(QColor("#64748B"));
            p.drawText(QRectF(x + pad, ty, largeurTexte, 16), Qt::AlignLeft | Qt::AlignVCenter,
                       QString::fromUtf8("Aucune équipe inscrite"));
        }
        for (int k = 0; k < nbAff; ++k) {
            const Equipe &eq = equipes[eqs[k]];
            p.setPen(Qt::NoPen);
            p.setBrush(couleurStatut(eq.statut));
            p.drawEllipse(QPointF(x + pad + 4, ty + 8), 4, 4);
            p.setPen(QColor("#334155"));
            p.drawText(QRectF(x + pad + 14, ty, largeurTexte - 14, 16), Qt::AlignLeft | Qt::AlignVCenter,
                       QFontMetrics(p.font()).elidedText(eq.nom + " (" + eq.membres + ")", Qt::ElideRight, largeurTexte - 14));
            ty += 16;
        }
        if (eqs.size() > maxAffichees) {
            p.setPen(QColor("#64748B"));
            p.drawText(QRectF(x + pad + 14, ty, largeurTexte - 14, 16), Qt::AlignLeft | Qt::AlignVCenter,
                       QString::fromUtf8("+ %1 autre(s)").arg(eqs.size() - maxAffichees));
        }
    }

    void placerControles() {
        if (comboVille) comboVille->setGeometry(14, 12, 220, 32);
        if (comboStatut) comboStatut->setGeometry(244, 12, 190, 32);
        if (btnPlus) btnPlus->setGeometry(14, 56, 34, 34);
        if (btnMoins) btnMoins->setGeometry(14, 92, 34, 34);
    }

    void clic(const QPoint &pos) {
        if (!rectPopup.isNull() && rectPopup.contains(pos)) {
            if (rectFermer.contains(pos)) idSelectionne = -1;
            update();
            return;
        }
        const auto ms = marqueurs();
        for (int i = ms.size() - 1; i >= 0; --i) {
            const bool sel = lieux[ms[i].index].id == idSelectionne;
            if (zonePin(ms[i].position, sel).contains(pos)) {
                idSelectionne = lieux[ms[i].index].id;
                update();
                return;
            }
        }
        if (idSelectionne != -1) {
            idSelectionne = -1;
            update();
        }
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.fillRect(rect(), QColor("#E5E3DF"));

        // Tuiles visibles.
        const QPoint o = origine();
        const int zt = qBound(0, int(std::floor(zoom + 1e-9)), 18);   // niveau de tuiles
        const double ts = 256.0 * std::pow(2.0, zoom - zt);          // taille d'une tuile à l'écran
        const int n = 1 << zt;
        const int tx0 = int(std::floor(o.x() / ts));
        const int tx1 = int(std::floor((o.x() + width()) / ts));
        const int ty0 = int(std::floor(o.y() / ts));
        const int ty1 = int(std::floor((o.y() + height()) / ts));
        for (int ty = ty0; ty <= ty1; ++ty) {
            if (ty < 0 || ty >= n) continue;
            for (int tx = tx0; tx <= tx1; ++tx) {
                const int txw = ((tx % n) + n) % n;
                dessinerTuile(p, zt, txw, ty, QRectF(tx * ts - o.x(), ty * ts - o.y(), ts, ts));
            }
        }

        if (erreursReseau >= 3 && cacheTuiles.isEmpty()) {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(255, 255, 255, 230));
            const QRectF b(width() / 2.0 - 230, height() / 2.0 - 24, 460, 48);
            p.drawRoundedRect(b, 10, 10);
            p.setPen(QColor("#B91C1C"));
            p.setFont(QFont("Segoe UI", 10, QFont::DemiBold));
            p.drawText(b, Qt::AlignCenter,
                       QString::fromUtf8("Connexion Internet requise pour afficher la carte OpenStreetMap"));
        }

        // Marqueurs des lieux de compétition (le marqueur sélectionné est dessiné en dernier).
        const auto ms = marqueurs();
        int sel = -1, nbAccueillies = 0, sansAdresse = 0;
        for (const LieuCompetition &l : lieux) if (!l.localisee) ++sansAdresse;
        for (int i = 0; i < ms.size(); ++i) {
            const LieuCompetition &l = lieux[ms[i].index];
            nbAccueillies += equipesDuLieu(l.id).size();
            if (l.id == idSelectionne) { sel = i; continue; }
            dessinerPin(p, ms[i].position, ms[i].couleur, false);
        }
        if (zoom >= 10.9) {
            const QFont f("Segoe UI", 8, QFont::DemiBold);
            p.setFont(f);
            const QFontMetrics fm(f);
            for (int i = 0; i < ms.size(); ++i) {
                if (i == sel) continue;
                const QString t = lieux[ms[i].index].nom.left(26);
                const QRectF r(ms[i].position.x() + 12, ms[i].position.y() - 26, fm.horizontalAdvance(t) + 10, 18);
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(255, 255, 255, 215));
                p.drawRoundedRect(r, 5, 5);
                p.setPen(QColor("#0F172A"));
                p.drawText(r, Qt::AlignCenter, t);
            }
        }
        rectPopup = QRectF();
        rectFermer = QRectF();
        if (sel >= 0) {
            dessinerPin(p, ms[sel].position, ms[sel].couleur, true);
            dessinerPopup(p, ms[sel]);
        } else if (idSelectionne != -1) {
            idSelectionne = -1;
        }

        // Légende.
        p.setPen(QPen(QColor("#D6E0E8"), 1));
        p.setBrush(QColor(255, 255, 255, 235));
        const QRectF leg(12, height() - 44, 560, 32);
        p.drawRoundedRect(leg, 9, 9);
        const QList<QPair<QString, QColor>> legende = {
            {QString::fromUtf8("Lieux de compétition (%1)").arg(ms.size()), QColor("#7C3AED")},
            {QString::fromUtf8("Équipes accueillies (%1)").arg(nbAccueillies), QColor("#10B981")},
            {QString::fromUtf8("Adresse inconnue (%1)").arg(sansAdresse), QColor("#EF4444")}};
        int lx = 26;
        p.setFont(QFont("Segoe UI", 8));
        for (const auto &it : legende) {
            p.setPen(Qt::NoPen);
            p.setBrush(it.second);
            p.drawEllipse(QPointF(lx, leg.center().y()), 5, 5);
            p.setPen(QColor("#334155"));
            p.drawText(QRectF(lx + 10, leg.top(), 170, leg.height()), Qt::AlignLeft | Qt::AlignVCenter, it.first);
            lx += 182;
        }

        // Attribution OpenStreetMap (obligatoire).
        const QString attribution = QString::fromUtf8("© OpenStreetMap contributors");
        p.setFont(QFont("Segoe UI", 8));
        const int aw = QFontMetrics(p.font()).horizontalAdvance(attribution) + 14;
        const QRectF att(width() - aw - 6, height() - 24, aw, 18);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 215));
        p.drawRoundedRect(att, 5, 5);
        p.setPen(QColor("#334155"));
        p.drawText(att, Qt::AlignCenter, attribution);
    }
    void resizeEvent(QResizeEvent *e) override {
        QWidget::resizeEvent(e);
        placerControles();
    }
    void wheelEvent(QWheelEvent *e) override {
        // Un cran de molette = 1 niveau, appliqué en douceur (animation), molette ou pavé tactile.
        const double delta = e->angleDelta().y() / 120.0;
        if (delta != 0.0) zoomerVers(e->position(), delta);
        e->accept();
    }
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button() != Qt::LeftButton) return;
        if (timerZoom && timerZoom->isActive()) { timerZoom->stop(); zoomCible = zoom; }
        pointPression = dernierPoint = e->position().toPoint();
        deplacement = true;
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        const QPoint pos = e->position().toPoint();
        if (deplacement && (e->buttons() & Qt::LeftButton)) {
            if ((pos - pointPression).manhattanLength() >= 5) setCursor(Qt::ClosedHandCursor);
            deplacer(pos.x() - dernierPoint.x(), pos.y() - dernierPoint.y());
            dernierPoint = pos;
            return;
        }
        bool surCible = rectFermer.contains(pos);
        if (!surCible) {
            const auto ms = marqueurs();
            for (const Marqueur &m : ms) {
                if (zonePin(m.position, lieux[m.index].id == idSelectionne).contains(pos)) { surCible = true; break; }
            }
        }
        setCursor(surCible ? Qt::PointingHandCursor : Qt::OpenHandCursor);
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if (e->button() != Qt::LeftButton) return;
        const QPoint pos = e->position().toPoint();
        const bool simpleClic = deplacement && (pos - pointPression).manhattanLength() < 5;
        deplacement = false;
        setCursor(Qt::OpenHandCursor);
        if (simpleClic) clic(pos);
    }
    void mouseDoubleClickEvent(QMouseEvent *e) override {
        zoomerVers(e->position(), +1.0);
    }

public:
    explicit CarteEquipesWidget(const QList<Equipe> &liste, QWidget *parent = nullptr)
        : QWidget(parent), equipes(liste)
    {
        lieux = chargerLieuxCompetitions();
        setMinimumSize(0, 500);
        setMouseTracking(true);
        setCursor(Qt::OpenHandCursor);

        timerZoom = new QTimer(this);
        timerZoom->setInterval(16);
        connect(timerZoom, &QTimer::timeout, this, [this]() { etapeZoom(); });

        reseau = new QNetworkAccessManager(this);
        const QString dossierCache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
        if (!dossierCache.isEmpty()) {
            auto *disque = new QNetworkDiskCache(this);
            disque->setCacheDirectory(dossierCache + "/osm_tiles");
            disque->setMaximumCacheSize(100LL * 1024 * 1024);
            reseau->setCache(disque);
        }

        const QString styleCombo =
            "QComboBox{background:white;color:#0F172A;border:1px solid #CBD5E1;border-radius:8px;"
            "padding:4px 10px;font-size:12px;}"
            "QComboBox QAbstractItemView{background:white;color:#0F172A;"
            "selection-background-color:#2563EB;selection-color:white;}";
        comboVille = new QComboBox(this);
        comboVille->setStyleSheet(styleCombo);
        comboVille->addItem(QString::fromUtf8("Toute la Tunisie"));
        for (const auto &v : villesTunisie) comboVille->addItem(v.first);
        comboVille->setCurrentIndex(comboVille->findText("Tunis", Qt::MatchFixedString));

        comboStatut = new QComboBox(this);
        comboStatut->setStyleSheet(styleCombo);
        comboStatut->addItem("Tous les statuts", QString());
        comboStatut->addItem("Active", QString("Active"));
        comboStatut->addItem("En cours", QString("En cours"));
        comboStatut->addItem(QString::fromUtf8("Incomplète"), QString::fromUtf8("Incomplète"));

        const QString styleBtn =
            "QPushButton{background:white;color:#0F172A;border:1px solid #CBD5E1;border-radius:8px;"
            "font-size:18px;font-weight:700;}"
            "QPushButton:hover{background:#EFF6FF;}";
        btnPlus = new QPushButton("+", this);
        btnMoins = new QPushButton(QString::fromUtf8("−"), this);
        btnPlus->setStyleSheet(styleBtn);
        btnMoins->setStyleSheet(styleBtn);
        btnPlus->setCursor(Qt::PointingHandCursor);
        btnMoins->setCursor(Qt::PointingHandCursor);

        connect(comboVille, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
            idSelectionne = -1;
            if (idx <= 0) { allerA(33.9, 9.6, 6); return; }
            const auto &v = villesTunisie[idx - 1];
            allerA(v.second.first, v.second.second, 12);
        });
        connect(comboStatut, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
            idSelectionne = -1;
            update();
        });
        connect(btnPlus, &QPushButton::clicked, this, [this]() { zoomerVers(QPointF(width() / 2.0, height() / 2.0), +1.0); });
        connect(btnMoins, &QPushButton::clicked, this, [this]() { zoomerVers(QPointF(width() / 2.0, height() / 2.0), -1.0); });

        // Vue initiale : Tunis.
        allerA(36.8065, 10.1815, 12);
        placerControles();
    }
    void setEquipes(const QList<Equipe> &liste) {
        equipes = liste;
        lieux = chargerLieuxCompetitions();
        echecs.clear();
        erreursReseau = 0;
        update();
    }
};


} // namespace

GestionEquipes::GestionEquipes(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::GestionEquipes)
{
    ui->setupUi(this);

    // ----- Module embarqué dans la page « Équipes » de HackTime -----
    setWindowFlags(Qt::Widget);          // pas une fenêtre séparée
    ui->sidebar->hide();                 // la navigation est celle de HackTime

    // Palette + style qui étaient dans l'ancien main.cpp : appliqués seulement à ce module
    QPalette lightPalette;
    lightPalette.setColor(QPalette::Window, QColor(0xF8FAFC));
    lightPalette.setColor(QPalette::WindowText, QColor(0x0F172A));
    lightPalette.setColor(QPalette::Base, QColor(0xFFFFFF));
    lightPalette.setColor(QPalette::AlternateBase, QColor(0xF1F5F9));
    lightPalette.setColor(QPalette::Text, QColor(0x1E293B));
    lightPalette.setColor(QPalette::Button, QColor(0xFFFFFF));
    lightPalette.setColor(QPalette::ButtonText, QColor(0x1E293B));
    lightPalette.setColor(QPalette::Highlight, QColor(0x2563EB));
    lightPalette.setColor(QPalette::HighlightedText, QColor(0xFFFFFF));
    lightPalette.setColor(QPalette::PlaceholderText, QColor(0x94A3B8));
    lightPalette.setColor(QPalette::ToolTipBase, QColor(0xFFFFFF));
    lightPalette.setColor(QPalette::ToolTipText, QColor(0x0F172A));
    setPalette(lightPalette);
    setStyleSheet(R"(
        QMainWindow { background-color: #F8FAFC; }
        QLabel { color: #0F172A; }
        QLineEdit, QComboBox, QDateEdit, QSpinBox, QTextEdit, QPlainTextEdit {
            background-color: #FFFFFF; color: #0F172A; border: 1px solid #CBD5E1;
            border-radius: 6px; padding: 3px 8px;
            selection-background-color: #2563EB; selection-color: #FFFFFF;
        }
        QLineEdit:focus, QComboBox:focus, QDateEdit:focus, QSpinBox:focus { border: 1px solid #2563EB; }
        QComboBox QAbstractItemView {
            background-color: #FFFFFF; color: #0F172A;
            selection-background-color: #DBEAFE; selection-color: #1E3A8A; outline: 0;
        }
        QToolTip { background-color: #FFFFFF; color: #0F172A; border: 1px solid #CBD5E1; }
        QTableWidget {
            background-color: #FFFFFF; gridline-color: #F1F5F9;
            border: 1px solid #E2E8F0; border-radius: 8px; color: #1E293B;
        }
        QHeaderView::section {
            background-color: #F8FAFC; color: #475569; padding: 8px;
            border: none; border-bottom: 1px solid #E2E8F0; font-weight: bold;
        }
    )");
    // Porte d'accueil : le port série est partagé avec les autres modules de HackTime,
    // il n'est ouvert que pendant que la fenêtre « Porte d'accueil » est affichée.
    porte = new PorteAccueil(this);
    PorteAccueil::assurerTables();
    PorteAccueil::genererCodesManquants();

    // Toute la page devient défilable verticalement : le tableau, le panneau droit
    // et la carte restent dans la même page, sans fenêtre séparée.
    pageScrollArea = new QScrollArea(centralWidget());
    pageScrollArea->setObjectName("pageEquipesScrollArea");
    pageScrollArea->setFrameShape(QFrame::NoFrame);
    pageScrollArea->setWidgetResizable(true);
    pageScrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    pageScrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    pageScrollArea->setStyleSheet(
        "QScrollArea{background:#F8FAFC;border:0;}"
        "QScrollBar:vertical{background:#E2E8F0;width:14px;margin:3px;border-radius:7px;}"
        "QScrollBar::handle:vertical{background:#64748B;min-height:48px;border-radius:6px;}"
        "QScrollBar::handle:vertical:hover{background:#334155;}"
        "QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical{height:0;}"
        "QScrollBar::add-page:vertical,QScrollBar::sub-page:vertical{background:transparent;}"
    );
    ui->page->setMinimumHeight(1240);
    pageScrollArea->setWidget(ui->page);

    // Le panneau droit est construit en C++ : aucune modification du schema Oracle.
    initialiserPanneauDroit();

    // Réserver la partie droite à la fiche permanente et conserver la liste à gauche.
    if (auto frameListe = ui->page->findChild<QFrame*>("frame_5")) {
        frameListe->setGeometry(0, 210, 770, 441);
    }
    ui->lineEdit->setGeometry(10, 250, 190, 28);
    ui->comboBoxCompetition->setGeometry(205, 250, 155, 28);
    ui->comboBoxStatus->setGeometry(365, 250, 105, 28);
    ui->comboBoxTrier->setGeometry(475, 250, 150, 28);
    ui->tableWidget->setGeometry(10, 280, 750, 331);
    ui->btnAjouter->hide();
    ui->btnStatistiques->hide();
    ui->btnPrev->move(610, 630);
    ui->btn1->move(635, 630);
    ui->btn2->move(660, 630);
    ui->btn3->move(685, 630);
    ui->btn4->move(710, 630);
    ui->btnNext->move(735, 630);

    // Afficher un seul logo, directement sur le fond sombre du sidebar.
    QLabel *logoLabel = new QLabel(ui->sidebar);
    logoLabel->setObjectName("hackTimeLogo");
    logoLabel->setAttribute(Qt::WA_TranslucentBackground, true);
    logoLabel->setStyleSheet("background: transparent; border: none;");
    QPixmap pixmap(":/new/prefix1/logo.png");
    if (!pixmap.isNull()) {
        logoLabel->setPixmap(
            pixmap.scaled(185, 82, Qt::KeepAspectRatio, Qt::SmoothTransformation)
        );
    } else {
        qWarning() << "Impossible de charger :/new/prefix1/logo.png";
    }
    logoLabel->setAlignment(Qt::AlignCenter);
    logoLabel->setGeometry(10, 18, 185, 82);

    QGraphicsOpacityEffect *fadeEffect = new QGraphicsOpacityEffect(this);
    logoLabel->setGraphicsEffect(fadeEffect);
    QPropertyAnimation *anim = new QPropertyAnimation(fadeEffect, "opacity", this);
    anim->setDuration(2000);
    anim->setStartValue(0.0);
    anim->setEndValue(1.0);
    anim->setEasingCurve(QEasingCurve::InOutQuad);
    anim->start();

    // Apply the responsive geometry after all interface panels have been created.
    resizeEvent(nullptr);

    // Carte intégrée directement dans la page Gestion des équipes.
    QLabel *titreCarte = new QLabel("🗺  Lieux des compétitions et équipes accueillies", ui->page);
    titreCarte->setObjectName("titreCarteEquipesInline");
    titreCarte->setStyleSheet("font-size:18px;font-weight:800;color:#0F172A;background:transparent;");

    QLabel *sousTitreCarte = new QLabel("Chaque marqueur est l'adresse d'une compétition : les équipes y sont accueillies • Cliquez sur un marqueur pour les détails", ui->page);
    sousTitreCarte->setObjectName("sousTitreCarteEquipesInline");
    sousTitreCarte->setStyleSheet("font-size:11px;color:#64748B;background:transparent;");

    if (!chargerEquipesDepuisOracle())
        qWarning() << "Chargement initial de la carte impossible depuis Oracle";
    CarteEquipesWidget *carteInline = new CarteEquipesWidget(toutesLesEquipes, ui->page);
    carteInline->setObjectName("carteEquipesInline");

    QPushButton *btnActualiserCarte = new QPushButton("↻ Actualiser", ui->page);
    btnActualiserCarte->setObjectName("btnActualiserCarteEquipes");
    btnActualiserCarte->setCursor(Qt::PointingHandCursor);
    btnActualiserCarte->setStyleSheet(
        "QPushButton{background:#0F766E;color:white;border:0;border-radius:8px;"
        "font-size:12px;font-weight:700;padding:6px 12px;}"
        "QPushButton:hover{background:#115E59;}");
    connect(btnActualiserCarte, &QPushButton::clicked, this, [this, carteInline]() {
        if (!chargerEquipesDepuisOracle()) {
            QMessageBox::warning(this, "Carte des équipes",
                                 "Impossible de récupérer les équipes depuis Oracle.");
            return;
        }
        carteInline->setEquipes(toutesLesEquipes);
    });
    QTimer::singleShot(0, this, [this]() { resizeEvent(nullptr); });

    QString btnBaseStyle = R"(
        QPushButton {
            background-color: transparent;
            color: #94A3B8;
            text-align: left;
            padding-left: 20px;
            font-size: 14px;
            font-weight: 500;
            border: none;
            border-radius: 8px;
            min-height: 42px;
        }
        QPushButton:hover {
            background-color: #1E293B;
            color: #FFFFFF;
        }
    )";

    QString btnActiveStyle = R"(
        QPushButton {
            background-color: #2563EB;
            color: #FFFFFF;
            text-align: left;
            padding-left: 20px;
            font-size: 14px;
            font-weight: bold;
            border: none;
            border-radius: 8px;
            min-height: 42px;
        }
    )";

    QList<QPushButton*> sidebarButtons = ui->sidebar->findChildren<QPushButton*>();   // seulement le menu latéral (caché)
    for (QPushButton *btn : sidebarButtons) {
        if (btn == ui->btnAjouter) continue;
        QString text = btn->text().trimmed();
        if (text.contains("Tableau", Qt::CaseInsensitive)) {
            btn->setText("  📊   Tableau de bord");
            btn->setStyleSheet(btnBaseStyle);
        } else if (text.contains("Compétition", Qt::CaseInsensitive)) {
            btn->setText("  🏆   Compétitions");
            btn->setStyleSheet(btnBaseStyle);
        } else if (text.contains("Équipe", Qt::CaseInsensitive) || text.contains("Equipe", Qt::CaseInsensitive)) {
            btn->setText("  👥   Équipes");
            btn->setStyleSheet(btnActiveStyle);
        } else if (text.contains("Participant", Qt::CaseInsensitive)) {
            btn->setText("  👤   Participants");
            btn->setStyleSheet(btnBaseStyle);
        } else if (text.contains("Atelier", Qt::CaseInsensitive)) {
            btn->setText("  🛠️   Atelier");
            btn->setStyleSheet(btnBaseStyle);
        } else if (text.contains("Employé", Qt::CaseInsensitive) || text.contains("Employe", Qt::CaseInsensitive)) {
            btn->setText("  🧑‍💼   Employés");
            btn->setStyleSheet(btnBaseStyle);
        } else if (text.contains("Paramètre", Qt::CaseInsensitive) || text.contains("Parametre", Qt::CaseInsensitive)) {
            btn->setText("  ⚙️   Paramètres");
            btn->setStyleSheet(btnBaseStyle);
        } else if (text.contains("Smart Team Advisor", Qt::CaseInsensitive)) {
            btn->setStyleSheet(
                "QPushButton{color:#C7D2FE;background:#1E293B;border:1px solid #334155;"
                "text-align:left;padding-left:12px;font-size:13px;font-weight:600;border-radius:8px;min-height:42px;}"
                "QPushButton:hover{background:#334155;color:white;}"
            );
        }
    }

    ui->tableWidget->setColumnCount(7);
    ui->tableWidget->setHorizontalHeaderLabels({"Nom de l'équipe", "Compétition", "Chef d'équipe", "Membres", "Date d'inscription", "Statut", "Actions"});
    ui->tableWidget->verticalHeader()->setVisible(false);
    ui->tableWidget->verticalHeader()->setDefaultSectionSize(46);
    ui->tableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui->tableWidget->setAlternatingRowColors(true);
    ui->tableWidget->setShowGrid(false);
    ui->tableWidget->setFrameShape(QFrame::NoFrame);
    ui->tableWidget->setStyleSheet(
        "QTableWidget{background:#FFFFFF;alternate-background-color:#F8FAFC;"
        "border:1px solid #E2E8F0;border-radius:7px;gridline-color:#E2E8F0;color:#1E293B;}"
        "QTableWidget::item{padding:7px;border-bottom:1px solid #EEF2F7;}"
        "QTableWidget::item:selected{background:#DBEAFE;color:#1E3A8A;}"
        "QHeaderView::section{background:#F1F5F9;color:#475569;padding:10px 7px;"
        "border:0;border-bottom:1px solid #DCE5F0;font-weight:700;}");

    ui->tableWidget->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->tableWidget->setSelectionMode(QAbstractItemView::SingleSelection);
    ui->tableWidget->setEnabled(true);

    // Charger les equipes depuis Oracle (et non depuis la liste de donnees fictives).
    toutesLesEquipes.clear();
    if (!chargerEquipesDepuisOracle()) {
        QMessageBox::warning(this, "Oracle",
                             "Impossible de charger les equipes depuis Oracle.\n"
                             "Verifiez la connexion et la table EQUIPE.");
    }
    ui->comboBoxCompetition->clear();
    ui->comboBoxCompetition->addItem("Toutes");
    QStringList nomsCompetitions;
    QSqlDatabase dbCompetitions = QSqlDatabase::database();
    if (dbCompetitions.isValid() && dbCompetitions.isOpen()) {
        QSqlQuery competitionsQuery(dbCompetitions);
        if (competitionsQuery.exec("SELECT NOM FROM COMPETITION ORDER BY ID_COMPETITION")) {
            while (competitionsQuery.next())
                nomsCompetitions.append(competitionsQuery.value(0).toString());
        }
    }
    ui->comboBoxCompetition->addItems(nomsCompetitions);
    chargerPage(1);

    qDebug() << "DEBUG - Nombre total :" << toutesLesEquipes.size();
    qDebug() << "DEBUG - Nombre affiche :" << equipesAffichees.size();

    connect(ui->tableWidget, &QTableWidget::cellClicked, this, &GestionEquipes::onTeamSelected);

    connect(ui->btn1, &QPushButton::clicked, this, [=](){ chargerPage(1); });
    connect(ui->btn2, &QPushButton::clicked, this, [=](){ chargerPage(2); });
    connect(ui->btn3, &QPushButton::clicked, this, [=](){ chargerPage(3); });
    connect(ui->btn4, &QPushButton::clicked, this, [=](){ chargerPage(4); });

    connect(ui->btnPrev, &QPushButton::clicked, this, [=](){ chargerPage(qMax(1, currentPage - 1)); });
    connect(ui->btnNext, &QPushButton::clicked, this, [=](){ chargerPage(qMin(4, currentPage + 1)); });

    connect(ui->lineEdit, &QLineEdit::textChanged, this, &GestionEquipes::filtrerEquipes);

    connect(ui->comboBoxCompetition, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &GestionEquipes::filtrerParComboBox);
    connect(ui->comboBoxStatus, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &GestionEquipes::filtrerParComboBox);
    connect(ui->comboBoxTrier, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &GestionEquipes::filtrerParComboBox);

    connect(ui->btnAjouter, &QPushButton::clicked, this, &GestionEquipes::on_btnAjouter_clicked);
    connect(ui->btnStatistiques, &QPushButton::clicked, this, &GestionEquipes::on_btnStatistiques_clicked);
    connect(ui->btnSmartAdvisor, &QPushButton::clicked,
            this, &GestionEquipes::ouvrirSmartTeamAdvisor);

    // Actualiser les equipes pour recuperer les participants ajoutes depuis l'autre interface.
    QTimer *actualisationTimer = new QTimer(this);
    connect(actualisationTimer, &QTimer::timeout, this, [this]() {
        if (chargerEquipesDepuisOracle()) {
            if (!ui->lineEdit->text().trimmed().isEmpty())
                filtrerEquipes(ui->lineEdit->text());
            else
                filtrerParComboBox();
        }
    });
    actualisationTimer->start(30000); // toutes les 30 secondes
}

namespace {
// Coordonnées d'une ville (liste villesTunisie) ; false si la ville n'est pas reconnue.
bool coordsVilleEquipe(const QString &ville, double &lat, double &lon)
{
    for (const auto &v : villesTunisie) {
        if (v.first.compare(ville.trimmed(), Qt::CaseInsensitive) == 0) {
            lat = v.second.first;
            lon = v.second.second;
            return true;
        }
    }
    return false;
}

// Distance à vol d'oiseau en km (formule de Haversine).
double distanceKm(double la1, double lo1, double la2, double lo2)
{
    const double R = 6371.0;
    const double rad = 3.14159265358979323846 / 180.0;
    const double dLat = (la2 - la1) * rad;
    const double dLon = (lo2 - lo1) * rad;
    const double a = std::sin(dLat / 2) * std::sin(dLat / 2)
                     + std::cos(la1 * rad) * std::cos(la2 * rad) * std::sin(dLon / 2) * std::sin(dLon / 2);
    return 2.0 * R * std::atan2(std::sqrt(a), std::sqrt(1.0 - a));
}
} // namespace

void GestionEquipes::ouvrirGuideAccueil()
{
    // Lecture seule depuis Oracle : aucune modification de la base.
    if (!chargerEquipesDepuisOracle()) {
        QMessageBox::warning(this, "Accueil & trajet",
                             "Impossible d'actualiser les données depuis Oracle.\n"
                             "Vérifiez la connexion puis réessayez.");
        return;
    }
    const QList<LieuCompetition> lieux = chargerLieuxCompetitions();
    QMap<int, LieuCompetition> lieuParId;
    for (const LieuCompetition &l : lieux) lieuParId.insert(l.id, l);

    struct Ligne {
        int equipe = 0;
        bool lieuConnu = false;
        bool distanceConnue = false;
        double km = 0;
        int minutes = 0;
    };

    QDialog dlg(this);
    dlg.setWindowTitle("Accueil & trajet");
    dlg.resize(1040, 700);
    QVBoxLayout *root = new QVBoxLayout(&dlg);
    root->setContentsMargins(18, 16, 18, 14);
    root->setSpacing(10);

    QLabel *titre = new QLabel("🧭  Accueil & trajet — rejoindre le lieu de la compétition", &dlg);
    titre->setStyleSheet("font-size:18px;font-weight:800;color:#0F172A;");
    root->addWidget(titre);
    QLabel *sousTitre = new QLabel(
        "Chaque équipe est accueillie à l'adresse de sa compétition. Consultez la distance, le temps de trajet "
        "estimé et envoyez une convocation avec l'adresse du lieu.", &dlg);
    sousTitre->setStyleSheet("font-size:12px;color:#64748B;");
    sousTitre->setWordWrap(true);
    root->addWidget(sousTitre);

    QHBoxLayout *filtres = new QHBoxLayout;
    filtres->addWidget(new QLabel("Compétition :", &dlg));
    QComboBox *comboComp = new QComboBox(&dlg);
    comboComp->addItem("Toutes", 0);
    for (const LieuCompetition &l : lieux) comboComp->addItem(l.nom, l.id);
    filtres->addWidget(comboComp);
    QCheckBox *checkLoin = new QCheckBox("Seulement les trajets > 50 km", &dlg);
    filtres->addSpacing(16);
    filtres->addWidget(checkLoin);
    filtres->addStretch();
    root->addLayout(filtres);

    QLabel *resume = new QLabel(&dlg);
    resume->setStyleSheet("font-weight:700;color:#1E293B;");
    root->addWidget(resume);

    QTableWidget *table = new QTableWidget(&dlg);
    table->setColumnCount(6);
    table->setHorizontalHeaderLabels({"Équipe", "Départ", "Compétition & adresse d'accueil", "Distance", "Trajet estimé", "Statut"});
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setAlternatingRowColors(true);
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(5, QHeaderView::ResizeToContents);
    root->addWidget(table, 3);

    QLabel *lblMessage = new QLabel("✉  Convocation à envoyer à l'équipe (modifiable) :", &dlg);
    lblMessage->setStyleSheet("font-weight:700;color:#334155;");
    root->addWidget(lblMessage);
    QTextEdit *detail = new QTextEdit(&dlg);
    detail->setPlaceholderText("Sélectionnez une équipe pour générer sa convocation.");
    root->addWidget(detail, 2);

    QHBoxLayout *bas = new QHBoxLayout;
    QPushButton *btnCopier = new QPushButton("📋  Copier la convocation", &dlg);
    btnCopier->setStyleSheet("QPushButton{background:#0F766E;color:white;border:0;border-radius:8px;"
                             "font-weight:700;padding:8px 16px;}QPushButton:hover{background:#115E59;}");
    QPushButton *btnFermer = new QPushButton("Fermer", &dlg);
    bas->addWidget(btnCopier);
    bas->addStretch();
    bas->addWidget(btnFermer);
    root->addLayout(bas);
    connect(btnFermer, &QPushButton::clicked, &dlg, &QDialog::accept);

    QList<Ligne> lignes;

    auto formatDuree = [](int minutes) {
        if (minutes < 60) return QString("%1 min").arg(minutes);
        return QString("%1 h %2").arg(minutes / 60).arg(minutes % 60, 2, 10, QChar('0'));
    };

    auto calculer = [&]() {
        QList<Ligne> res;
        const int filtre = comboComp->currentData().toInt();
        for (int i = 0; i < toutesLesEquipes.size(); ++i) {
            const Equipe &e = toutesLesEquipes[i];
            if (filtre != 0 && e.idCompetition != filtre) continue;
            Ligne l;
            l.equipe = i;
            const auto it = lieuParId.constFind(e.idCompetition);
            l.lieuConnu = (it != lieuParId.constEnd()) && it->localisee;
            double la = 0, lo = 0;
            if (l.lieuConnu && coordsVilleEquipe(e.ville, la, lo)) {
                l.distanceConnue = true;
                // Distance à vol d'oiseau, corrigée par un facteur routier de 1,3 ; vitesse moyenne 70 km/h.
                l.km = distanceKm(la, lo, it->lat, it->lon);
                l.minutes = int(l.km * 1.3 / 70.0 * 60.0) + (l.km < 3.0 ? 10 : 0);
            }
            if (checkLoin->isChecked() && !(l.distanceConnue && l.km > 50.0)) continue;
            res.append(l);
        }
        std::sort(res.begin(), res.end(), [](const Ligne &x, const Ligne &y) {
            if (x.distanceConnue != y.distanceConnue) return x.distanceConnue;
            return x.km > y.km;
        });
        return res;
    };

    auto convocation = [&](const Ligne &l) {
        const Equipe &e = toutesLesEquipes[l.equipe];
        const auto it = lieuParId.constFind(e.idCompetition);
        QString lieuTxt = QString::fromUtf8("(adresse à confirmer)");
        QString dateTxt;
        QString nomComp = e.competition;
        if (it != lieuParId.constEnd()) {
            nomComp = it->nom;
            QStringList parts;
            if (!it->adresse.isEmpty()) parts << it->adresse;
            if (!it->ville.isEmpty() && !it->adresse.contains(it->ville, Qt::CaseInsensitive)) parts << it->ville;
            if (!parts.isEmpty()) lieuTxt = parts.join(", ");
            if (!it->date.isEmpty()) dateTxt = "\nDate : " + it->date;
        }
        QString trajet;
        if (l.distanceConnue)
            trajet = QString("\n\nDepuis %1, le lieu se trouve à environ %2 km (trajet estimé : %3). "
                             "Prévoyez votre départ en conséquence.")
                         .arg(e.ville).arg(l.km, 0, 'f', 0).arg(formatDuree(l.minutes));
        return QString("Bonjour équipe %1,\n\n"
                       "Votre équipe est inscrite à la compétition « %2 ». Vous serez accueillis au lieu suivant :\n\n"
                       "Lieu : %3%4%5\n\n"
                       "Merci de vous présenter avec votre badge à l'accueil. "
                       "En cas d'empêchement, prévenez-nous au plus vite.\n\n"
                       "Cordialement,\nL'organisation HackTime")
            .arg(e.nom, nomComp, lieuTxt, dateTxt, trajet);
    };

    auto afficherSelection = [&](int row) {
        if (row < 0 || row >= lignes.size()) { detail->clear(); return; }
        detail->setPlainText(convocation(lignes[row]));
    };

    auto remplir = [&]() {
        lignes = calculer();
        table->setRowCount(0);
        table->setRowCount(lignes.size());
        int sansLieu = 0, loin = 0;
        for (int r = 0; r < lignes.size(); ++r) {
            const Ligne &l = lignes[r];
            const Equipe &e = toutesLesEquipes[l.equipe];
            const auto it = lieuParId.constFind(e.idCompetition);
            QString lieuTxt = e.competition;
            if (it != lieuParId.constEnd()) {
                lieuTxt = it->nom;
                if (!it->adresse.isEmpty()) lieuTxt += " — " + it->adresse;
                else if (!it->ville.isEmpty()) lieuTxt += " — " + it->ville;
                else lieuTxt += QString::fromUtf8(" — adresse non renseignée");
            }
            if (!l.lieuConnu) ++sansLieu;
            if (l.distanceConnue && l.km > 50.0) ++loin;
            const QStringList textes = {
                e.nom,
                e.ville.isEmpty() ? "-" : e.ville,
                lieuTxt,
                l.distanceConnue ? (l.km < 1.0 ? QString("< 1 km") : QString("%1 km").arg(l.km, 0, 'f', 0)) : "-",
                l.distanceConnue ? formatDuree(l.minutes) : "-",
                e.statut
            };
            for (int c = 0; c < textes.size(); ++c) {
                QTableWidgetItem *item = new QTableWidgetItem(textes[c]);
                item->setToolTip(textes[c]);
                if (c == 3 || c == 4) item->setTextAlignment(Qt::AlignCenter);
                table->setItem(r, c, item);
            }
        }
        table->resizeRowsToContents();
        QString txt = QString("%1 équipe(s) • %2 avec un trajet > 50 km").arg(lignes.size()).arg(loin);
        if (sansLieu > 0)
            txt += QString(" • %1 sans adresse de compétition (distance non calculée)").arg(sansLieu);
        resume->setText(txt);
        if (!lignes.isEmpty()) table->setCurrentCell(0, 0);
        afficherSelection(lignes.isEmpty() ? -1 : 0);
        btnCopier->setText("📋  Copier la convocation");
    };

    connect(comboComp, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [&](int) { remplir(); });
    connect(checkLoin, &QCheckBox::toggled, &dlg, [&](bool) { remplir(); });
    connect(table, &QTableWidget::currentCellChanged, &dlg, [&](int row, int, int, int) {
        afficherSelection(row);
        btnCopier->setText("📋  Copier la convocation");
    });
    connect(btnCopier, &QPushButton::clicked, &dlg, [&]() {
        if (detail->toPlainText().trimmed().isEmpty()) return;
        QGuiApplication::clipboard()->setText(detail->toPlainText());
        btnCopier->setText("✔  Convocation copiée");
    });

    remplir();
    dlg.exec();
}

void GestionEquipes::ouvrirPorteAccueil()
{
    // Scénario Arduino : le participant tape son code sur le clavier, Qt vérifie dans Oracle, le moteur ouvre la porte.
    if (!porte) porte = new PorteAccueil(this);
    emit portSerieDemande();   // HackTime libère le port de sa borne
    porte->connecter();
    PorteAccueil::assurerTables();
    PorteAccueil::genererCodesManquants();

    QDialog dlg(this);
    dlg.setWindowTitle("Porte d'accueil");
    dlg.resize(820, 600);
    QVBoxLayout *root = new QVBoxLayout(&dlg);
    root->setContentsMargins(18, 16, 18, 14);
    root->setSpacing(10);

    QLabel *titre = new QLabel("🚪  Porte d'accueil — accès par code personnel", &dlg);
    titre->setStyleSheet("font-size:18px;font-weight:800;color:#0F172A;");
    root->addWidget(titre);
    QLabel *info = new QLabel(
        "Chaque participant possède un code à 6 chiffres. Il le tape sur le clavier de la borne puis « # » : "
        "Qt vérifie le code dans Oracle, l'inscrit dans le journal et commande le moteur qui ouvre la porte. "
        "Un code inconnu laisse la porte fermée.", &dlg);
    info->setStyleSheet("font-size:12px;color:#64748B;");
    info->setWordWrap(true);
    root->addWidget(info);

    QLabel *etat = new QLabel(&dlg);
    root->addWidget(etat);
    auto majEtat = [&]() {
        const bool ok = porte->estConnecte();
        etat->setText((ok ? "● " : "○ ") + porte->etat());
        etat->setStyleSheet(QString("font-size:12px;font-weight:600;color:%1;").arg(ok ? "#15803D" : "#94A3B8"));
    };
    majEtat();

    // Dernier message brut reçu de la carte : montre si le clavier envoie bien « K|123456 »
    QLabel *dernierMessage = new QLabel("Dernier message de la carte : aucun", &dlg);
    dernierMessage->setStyleSheet("font-size:12px;color:#64748B;");
    root->addWidget(dernierMessage);
    connect(porte, &PorteAccueil::ligneRecue, &dlg, [&](const QString &ligne) {
        if (!ligne.startsWith("D|"))                 // les « D| » (saisie en direct) sont affichés ailleurs
            dernierMessage->setText("Dernier message de la carte : " + ligne);
    });

    // Saisie manuelle : permet de tester sans clavier branché
    QHBoxLayout *saisie = new QHBoxLayout;
    saisie->addWidget(new QLabel("Tester un code :", &dlg));
    QLineEdit *champCode = new QLineEdit(&dlg);
    champCode->setPlaceholderText("123456");
    champCode->setMaxLength(6);
    champCode->setValidator(new QRegularExpressionValidator(QRegularExpression("^[0-9]{0,6}$"), champCode));
    champCode->setMaximumWidth(140);
    QPushButton *btnVerifier = new QPushButton("✅  Vérifier le code", &dlg);
    btnVerifier->setStyleSheet("QPushButton{background:#16A34A;color:white;border:0;border-radius:8px;"
                               "font-weight:700;padding:8px 14px;}QPushButton:hover{background:#15803D;}");
    saisie->addWidget(champCode);
    saisie->addWidget(btnVerifier);
    saisie->addStretch();
    root->addLayout(saisie);

    QLabel *resultat = new QLabel("En attente d'un code (clavier ou test manuel).", &dlg);
    resultat->setWordWrap(true);
    resultat->setMinimumHeight(40);
    resultat->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    resultat->setStyleSheet("font-size:12px;color:#64748B;");
    root->addWidget(resultat);

    QLabel *titreJournal = new QLabel("Dernières entrées", &dlg);
    titreJournal->setStyleSheet("font-weight:700;color:#334155;");
    root->addWidget(titreJournal);

    QTableWidget *table = new QTableWidget(&dlg);
    table->setColumnCount(4);
    table->setHorizontalHeaderLabels({"Heure", "Participant", "Équipe", "Résultat"});
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setAlternatingRowColors(true);
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    root->addWidget(table, 1);

    auto rafraichir = [&]() {
        const QList<QStringList> lignes = PorteAccueil::dernieresEntrees(15);
        table->setRowCount(lignes.size());
        for (int r = 0; r < lignes.size(); ++r)
            for (int c = 0; c < 4; ++c)
                table->setItem(r, c, new QTableWidgetItem(lignes[r][c]));
    };
    rafraichir();

    auto afficher = [&](const PorteAccueil::Resultat &r) {
        resultat->setText(r.message);
        resultat->setStyleSheet(QString("font-size:12px;font-weight:700;color:%1;")
                                    .arg(r.autorise ? "#15803D" : "#B91C1C"));
    };
    // Un code tapé sur le clavier de la borne arrive ici automatiquement.
    connect(porte, &PorteAccueil::codeTraite, &dlg, [&](const PorteAccueil::Resultat &r) {
        afficher(r);
        rafraichir();
    });

    auto verifierSaisie = [&]() {
        if (champCode->text().isEmpty()) return;
        porte->traiterCode(champCode->text());      // le résultat s'affiche via le signal codeTraite
        champCode->clear();
        majEtat();
    };
    // Les chiffres tapés sur le clavier de la borne apparaissent en direct dans ce champ.
    connect(porte, &PorteAccueil::saisieClavier, &dlg, [&](const QString &chiffres) {
        champCode->setText(chiffres);
    });
    connect(btnVerifier, &QPushButton::clicked, &dlg, verifierSaisie);
    connect(champCode, &QLineEdit::returnPressed, &dlg, verifierSaisie);

    // Liste des codes (à remettre aux participants) + export
    QPushButton *btnCodes = new QPushButton("🔑  Codes d'accès des participants", &dlg);
    QPushButton *btnReco = new QPushButton("Reconnecter", &dlg);
    QPushButton *btnFermer = new QPushButton("Fermer", &dlg);
    QHBoxLayout *bas = new QHBoxLayout;
    bas->addWidget(btnCodes);
    bas->addWidget(btnReco);
    bas->addStretch();
    bas->addWidget(btnFermer);
    root->addLayout(bas);

    connect(btnFermer, &QPushButton::clicked, &dlg, &QDialog::accept);
    connect(btnReco, &QPushButton::clicked, &dlg, [&]() { porte->connecter(); majEtat(); });
    connect(btnCodes, &QPushButton::clicked, &dlg, [&]() {
        QDialog dc(&dlg);
        dc.setWindowTitle("Codes d'accès");
        dc.resize(620, 520);
        QVBoxLayout *l = new QVBoxLayout(&dc);
        QLabel *t = new QLabel("🔑  Codes d'accès des participants", &dc);
        t->setStyleSheet("font-size:16px;font-weight:800;color:#0F172A;");
        l->addWidget(t);
        QLabel *n = new QLabel("Chaque code est unique. Il figure aussi sur le badge PDF du participant.", &dc);
        n->setStyleSheet("font-size:12px;color:#64748B;");
        l->addWidget(n);

        QTableWidget *tc = new QTableWidget(&dc);
        tc->setColumnCount(3);
        tc->setHorizontalHeaderLabels({"Participant", "Équipe", "Code"});
        tc->setEditTriggers(QAbstractItemView::NoEditTriggers);
        tc->setAlternatingRowColors(true);
        tc->verticalHeader()->setVisible(false);
        tc->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
        tc->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
        tc->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
        l->addWidget(tc, 1);

        QList<QStringList> codes;
        auto charger = [&]() {
            codes = PorteAccueil::listerCodes();
            tc->setRowCount(codes.size());
            for (int r = 0; r < codes.size(); ++r)
                for (int c = 0; c < 3; ++c)
                    tc->setItem(r, c, new QTableWidgetItem(codes[r][c]));
        };
        charger();

        QHBoxLayout *b = new QHBoxLayout;
        QPushButton *btnGen = new QPushButton("Générer les codes manquants", &dc);
        QPushButton *btnCsv = new QPushButton("Exporter en CSV", &dc);
        QPushButton *btnOk = new QPushButton("Fermer", &dc);
        b->addWidget(btnGen);
        b->addWidget(btnCsv);
        b->addStretch();
        b->addWidget(btnOk);
        l->addLayout(b);

        connect(btnOk, &QPushButton::clicked, &dc, &QDialog::accept);
        connect(btnGen, &QPushButton::clicked, &dc, [&]() {
            const int crees = PorteAccueil::genererCodesManquants();
            charger();
            QMessageBox::information(&dc, "Codes d'accès", QString("%1 code(s) créé(s).").arg(crees));
        });
        connect(btnCsv, &QPushButton::clicked, &dc, [&]() {
            const QString chemin = QFileDialog::getSaveFileName(&dc, "Exporter les codes", "codes_acces.csv",
                                                                "Fichiers CSV (*.csv)");
            if (chemin.isEmpty()) return;
            QFile f(chemin);
            if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
                QMessageBox::warning(&dc, "Codes d'accès", "Impossible d'écrire le fichier.");
                return;
            }
            QString contenu = "Participant;Équipe;Code\n";
            for (const QStringList &ligne : codes) contenu += ligne.join(';') + "\n";
            f.write("\xEF\xBB\xBF");                 // BOM UTF-8 : Excel affiche bien les accents
            f.write(contenu.toUtf8());
        });
        dc.exec();
    });

    dlg.exec();

    porte->deconnecter();
    emit portSerieLibere();
}

void GestionEquipes::ouvrirSmartTeamAdvisor()
{
    // Actualisation en lecture seule depuis Oracle avant le diagnostic.
    if (!chargerEquipesDepuisOracle()) {
        QMessageBox::warning(this, "Smart Team Advisor",
                             "Impossible d'actualiser les données depuis Oracle.\n"
                             "Vérifiez la connexion avant de lancer l'analyse.");
        return;
    }

    int totalEquipes = toutesLesEquipes.size();
    int sansMembres = 0;
    int sansChef = 0;
    int enCours = 0;
    int capaciteDisponible = 0;
    int placesDisponibles = 0;

    QStringList recommandations;
    for (const Equipe &equipe : toutesLesEquipes) {
        const int nbMembres = equipe.nomsMembres.size();
        const int maximum = equipe.maxMembres;

        if (nbMembres == 0) {
            ++sansMembres;
            recommandations << QString("<b>%1</b> : aucun participant enregistré. "
                                        "Priorité élevée : vérifier l'inscription ou l'affectation des membres.")
                                   .arg(equipe.nom.toHtmlEscaped());
        }
        if (equipe.idChef <= 0 || equipe.chef == "-") {
            ++sansChef;
            recommandations << QString("<b>%1</b> : aucun chef d'équipe identifié. "
                                        "Recommandation : désigner un chef parmi les participants existants.")
                                   .arg(equipe.nom.toHtmlEscaped());
        }
        if (maximum > 0 && nbMembres < maximum) {
            ++enCours;
            placesDisponibles += (maximum - nbMembres);
            ++capaciteDisponible;
        }
    }

    int participantsSansEquipe = 0;
    QSqlDatabase db = QSqlDatabase::database();
    if (db.isValid() && db.isOpen()) {
        QSqlQuery q(db);
        if (q.exec("SELECT COUNT(*) FROM PARTICIPANT WHERE ID_EQUIPE IS NULL") && q.next())
            participantsSansEquipe = q.value(0).toInt();
    }

    QDialog dialog(this);
    dialog.setWindowTitle("HackTime - Smart Team Advisor");
    dialog.setMinimumSize(820, 650);
    dialog.resize(1020, 760);
    dialog.setStyleSheet(
        "QDialog{background:#F1F5FB;} QLabel{color:#14213D;}"
        "QPushButton#closeAdvisor{background:#2457D6;color:white;border:0;border-radius:9px;"
        "padding:11px 25px;font-weight:700;font-size:13px;}"
        "QPushButton#closeAdvisor:hover{background:#1746B8;}"
    );

    QVBoxLayout *root = new QVBoxLayout(&dialog);
    root->setContentsMargins(26, 22, 26, 22);
    root->setSpacing(15);

    // En-tête éditorial : icône, titre, description et statut de lecture seule.
    QFrame *hero = new QFrame(&dialog);
    hero->setStyleSheet("QFrame{background:#FFFFFF;border:1px solid #DCE6F4;border-radius:15px;}");
    QHBoxLayout *heroLayout = new QHBoxLayout(hero);
    heroLayout->setContentsMargins(18, 15, 18, 15);
    heroLayout->setSpacing(14);
    QLabel *heroIcon = new QLabel("✦", hero);
    heroIcon->setAlignment(Qt::AlignCenter);
    heroIcon->setFixedSize(52, 52);
    heroIcon->setStyleSheet("background:#E9EFFF;color:#315BD6;border-radius:14px;font-size:29px;font-weight:800;");
    QVBoxLayout *heroText = new QVBoxLayout;
    heroText->setSpacing(3);
    QLabel *title = new QLabel("Smart Team Advisor", hero);
    title->setStyleSheet("font-size:25px;font-weight:800;color:#14213D;border:0;");
    QLabel *subtitle = new QLabel(
        "Votre copilote opérationnel pour détecter les risques et guider les décisions.", hero);
    subtitle->setStyleSheet("font-size:12px;color:#64748B;border:0;");
    heroText->addWidget(title);
    heroText->addWidget(subtitle);
    QLabel *readOnly = new QLabel("●  ORACLE · LECTURE SEULE", hero);
    readOnly->setAlignment(Qt::AlignCenter);
    readOnly->setStyleSheet("background:#E8F7F0;color:#16845B;border:1px solid #C7EBDD;"
                            "border-radius:10px;padding:9px 12px;font-size:10px;font-weight:800;");
    heroLayout->addWidget(heroIcon);
    heroLayout->addLayout(heroText, 1);
    heroLayout->addWidget(readOnly);
    root->addWidget(hero);

    QGridLayout *cards = new QGridLayout;
    cards->setHorizontalSpacing(10);
    cards->setVerticalSpacing(10);
    auto addCard = [&](int row, int col, const QString &label, int value, const QString &color) {
        QFrame *card = new QFrame(&dialog);
        card->setMinimumHeight(104);
        card->setStyleSheet(QString("QFrame{background:#FFFFFF;border:1px solid #DFE7F2;"
                                     "border-top:4px solid %1;border-radius:13px;}").arg(color));
        QVBoxLayout *layout = new QVBoxLayout(card);
        layout->setContentsMargins(15, 12, 15, 12);
        layout->setSpacing(5);
        QLabel *v = new QLabel(QString::number(value), card);
        v->setStyleSheet(QString("font-size:30px;font-weight:850;color:%1;border:0;").arg(color));
        QLabel *l = new QLabel(label, card);
        l->setStyleSheet("font-size:11px;color:#64748B;border:0;font-weight:600;");
        layout->addWidget(v);
        layout->addWidget(l);
        cards->addWidget(card, row, col);
    };
    addCard(0, 0, "Total équipes", totalEquipes, "#2563EB");
    addCard(0, 1, "Sans membres", sansMembres, "#DC6B36");
    addCard(0, 2, "Sans chef", sansChef, "#7C3AED");
    addCard(0, 3, "Places disponibles", placesDisponibles, "#0F9D78");
    root->addLayout(cards);

    QHBoxLayout *sectionRow = new QHBoxLayout;
    QLabel *section = new QLabel("Diagnostic & recommandations", &dialog);
    section->setStyleSheet("font-size:17px;font-weight:800;color:#172B4D;");
    QLabel *countBadge = new QLabel(QString("%1 POINTS À EXAMINER").arg(recommandations.size()), &dialog);
    countBadge->setStyleSheet("background:#FFF3E8;color:#B85A20;border:1px solid #F6D8C2;"
                              "border-radius:8px;padding:6px 10px;font-size:10px;font-weight:800;");
    sectionRow->addWidget(section);
    sectionRow->addStretch();
    sectionRow->addWidget(countBadge);
    root->addLayout(sectionRow);

    QTextBrowser *report = new QTextBrowser(&dialog);
    report->setOpenExternalLinks(false);
    report->setStyleSheet("QTextBrowser{background:#FFFFFF;border:1px solid #DCE5F1;"
                          "border-radius:13px;padding:15px;color:#334155;font-size:13px;}"
                          "QScrollBar:vertical{width:10px;background:#F1F5F9;margin:4px;border-radius:5px;}"
                          "QScrollBar::handle:vertical{background:#B8C7DC;border-radius:5px;min-height:25px;}");
    QString html = "<html><body style='font-family:Segoe UI,Arial;font-size:13px;color:#334155;margin:4px;'>";
    html += QString("<div style='background:#F3F6FC;border:1px solid #E1E9F5;border-radius:10px;"
                    "padding:12px 14px;margin-bottom:12px;'>"
                    "<span style='color:#64748B;font-size:10px;font-weight:700;letter-spacing:1px;'>VUE D'ENSEMBLE</span>"
                    "<p style='margin:5px 0 0 0;font-size:14px;color:#203452;'><b>%1 équipes</b> analysées "
                    " · <b>%2</b> avec capacité disponible · <b style='color:#16845B;'>%3 places</b> restantes.</p></div>")
                 .arg(totalEquipes).arg(enCours).arg(placesDisponibles);

    if (participantsSansEquipe > 0) {
        html += QString("<div style='background:#FFF7ED;border:1px solid #F8D7B8;padding:11px 13px;"
                        "border-radius:9px;margin:10px 0;'><b style='color:#B85A20;'>⚠ Participants sans équipe</b>"
                        "<p style='margin:4px 0 0 0;'>%1 participant(s) à vérifier : confirmer l'inscription "
                        "ou procéder à leur affectation.</p></div>")
                    .arg(participantsSansEquipe);
    } else {
        html += "<div style='background:#EAF8F1;border:1px solid #CDEBDD;padding:10px 13px;"
                "border-radius:9px;margin:10px 0;color:#176B4D;'><b>✓ Aucun participant sans équipe détecté</b>"
                "<span style='color:#477A67;'> · Contrôle effectué sur ID_EQUIPE</span></div>";
    }

    if (recommandations.isEmpty()) {
        html += "<div style='background:#EAF8F1;border:1px solid #CDEBDD;padding:12px;"
                "border-radius:9px;color:#176B4D;'><b>✓ Aucun point d'attention détecté</b>"
                "<p style='margin:4px 0 0 0;'>Les règles d'analyse actuelles ne signalent aucune anomalie.</p></div>";
    } else {
        html += "<div style='font-weight:800;color:#263B5A;margin:15px 0 8px 0;'>Actions suggérées</div><ol style='padding-left:23px;'>";
        for (const QString &item : recommandations)
            html += "<li style='margin:0 0 12px 0;padding:9px 11px;background:#F8FAFD;"
                    "border:1px solid #E9EEF6;border-radius:8px;line-height:1.55;'>" + item + "</li>";
        html += "</ol>";
    }

    html += "<div style='border-top:1px solid #E7EDF5;margin-top:14px;padding-top:10px;"
            "color:#718096;font-size:10px;'>Les recommandations sont des aides à la décision. "
            "Aucune donnée n'a été modifiée ; l'analyse utilise uniquement des requêtes SELECT.</div>"
            "</body></html>";
    report->setHtml(html);
    root->addWidget(report, 1);

    QLabel *footer = new QLabel("Analyse locale C++  ·  Données Oracle  ·  Actualisation à l'ouverture", &dialog);
    footer->setStyleSheet("font-size:10px;color:#8291A7;padding-left:2px;");
    root->addWidget(footer);

    QHBoxLayout *buttons = new QHBoxLayout;
    buttons->addStretch();
    QPushButton *closeButton = new QPushButton("Fermer", &dialog);
    closeButton->setObjectName("closeAdvisor");
    connect(closeButton, &QPushButton::clicked, &dialog, &QDialog::accept);
    buttons->addWidget(closeButton);
    root->addLayout(buttons);

    dialog.exec();
}

GestionEquipes::~GestionEquipes()
{
    delete ui;
}

void GestionEquipes::on_btnStatistiques_clicked()
{
    // La fenêtre est créée une seule fois puis réaffichée à chaque clic.
    if (!dlgStatistiques) {
        dlgStatistiques = new QDialog(this);
        dlgStatistiques->setWindowTitle("Statistiques des équipes");
        dlgStatistiques->setMinimumSize(480, 620);
        dlgStatistiques->setStyleSheet("QDialog{background:white;}");
        QWidget *dlgContenu = dlgStatistiques;
        QVBoxLayout *dlgLayout = new QVBoxLayout(dlgContenu);
        dlgLayout->setContentsMargins(18, 16, 18, 16);
        dlgLayout->setSpacing(8);
        QLabel *titreStats = new QLabel("📊  Statistiques de performance", dlgContenu);
        titreStats->setStyleSheet("font-size:15px;font-weight:700;color:#1E293B;");
        dlgLayout->addWidget(titreStats);

        QGridLayout *statsGrid = new QGridLayout;
        statsGrid->setHorizontalSpacing(6);
        statsGrid->setVerticalSpacing(4);
        auto makeStat = [dlgContenu](const QString &caption, const QString &color, QLabel **value) {
            QFrame *card = new QFrame(dlgContenu);
            card->setStyleSheet("QFrame{background:#F8FAFC;border:1px solid #E2E8F0;border-radius:6px;}");
            QVBoxLayout *v = new QVBoxLayout(card);
            v->setContentsMargins(7,5,7,5);
            QLabel *t = new QLabel(caption, card);
            t->setStyleSheet("color:#64748B;font-size:10px;border:0;");
            *value = new QLabel("0", card);
            (*value)->setStyleSheet(QString("color:%1;font-size:19px;font-weight:700;border:0;").arg(color));
            v->addWidget(t); v->addWidget(*value);
            return card;
        };
        QLabel *vTotal=nullptr, *vActives=nullptr, *vCours=nullptr, *vIncompletes=nullptr;
        statsGrid->addWidget(makeStat("Total équipes", "#2563EB", &vTotal),0,0);
        statsGrid->addWidget(makeStat("Actives", "#10B981", &vActives),0,1);
        statsGrid->addWidget(makeStat("En cours", "#F59E0B", &vCours),1,0);
        statsGrid->addWidget(makeStat("Incomplètes", "#EF4444", &vIncompletes),1,1);
        dlgLayout->addLayout(statsGrid);

        lblStatTotal = vTotal;
        lblStatActives = vActives;
        lblStatCours = vCours;
        lblStatIncompletes = vIncompletes;

        QLabel *courbeTitre = new QLabel("📈  Évolution des inscriptions", dlgContenu);
        courbeTitre->setStyleSheet("font-weight:600;color:#334155;");
        dlgLayout->addWidget(courbeTitre);
        dlgLayout->addWidget(new CourbeChartWidget(dlgContenu));
        QLabel *barTitre = new QLabel("📊  État des équipes", dlgContenu);
        barTitre->setStyleSheet("font-weight:600;color:#334155;");
        dlgLayout->addWidget(barTitre);
        dlgLayout->addWidget(new BarChartWidget(0, 0, dlgContenu));

        dlgLayout->addStretch(1);
    }
    actualiserStatistiques();
    dlgStatistiques->show();
    dlgStatistiques->raise();
    dlgStatistiques->activateWindow();
}

void GestionEquipes::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);

    QWidget *central = centralWidget();
    if (!central || !ui || !ui->page)
        return;

    const int sidebarWidth = 0;   // la sidebar de HackTime est utilisée à la place
    const int centralWidth = central->width();
    const int centralHeight = central->height();
    QFrame *sidebar = central->findChild<QFrame*>("sidebar");
    if (sidebar)
        sidebar->setGeometry(0, 0, sidebarWidth, centralHeight);

    const int pageWidth = qMax(0, centralWidth - sidebarWidth);
    if (pageScrollArea) {
        pageScrollArea->setGeometry(sidebarWidth, 0, pageWidth, centralHeight);
        ui->page->setMinimumWidth(qMax(0, pageScrollArea->viewport()->width()));
        ui->page->setMinimumHeight(1240);
    } else {
        ui->page->setGeometry(sidebarWidth, 0, pageWidth, centralHeight);
    }

    // Four compact KPI cards across the page.
    const int kpiMargin = 20;
    const int kpiGap = 12;
    const int kpiWidth = qMax(150, (pageWidth - 2 * kpiMargin - 3 * kpiGap) / 4);
    const QList<QFrame*> kpiCards = ui->page->findChildren<QFrame*>("kpiCard");
    for (int i = 0; i < kpiCards.size(); ++i)
        kpiCards[i]->setGeometry(kpiMargin + i * (kpiWidth + kpiGap), 128, kpiWidth, 62);

    // Keep the list and the details panel side by side while adapting their widths.
    const int margin = 10;
    const int gap = 10;
    const int panelWidth = qBound(280, pageWidth / 3, 340);
    const int listWidth = qMax(430, pageWidth - (2 * margin) - gap - panelWidth);
    const int contentY = 208;
    const int contentHeight = qMax(300, qMin(360, centralHeight - contentY - 250));

    QFrame *listFrame = ui->page->findChild<QFrame*>("frame_5");
    if (listFrame)
        listFrame->setGeometry(margin, contentY, listWidth, contentHeight);

    if (panneauDroit)
        panneauDroit->setGeometry(margin + listWidth + gap, contentY,
                                  qMax(250, pageWidth - (margin + listWidth + gap) - margin),
                                  contentHeight);

    // Search and filters share the available list width.
    const int filterY = contentY + 40;
    const int filterGap = 6;
    const int usable = qMax(400, listWidth - (2 * margin));
    const int searchW = qMax(120, int(usable * 0.34));
    const int competitionW = qMax(100, int(usable * 0.27));
    const int statusW = qMax(85, int(usable * 0.17));
    const int sortW = qMax(90, usable - searchW - competitionW - statusW - 3 * filterGap);

    ui->lineEdit->setGeometry(margin, filterY, searchW, 28);
    ui->comboBoxCompetition->setGeometry(margin + searchW + filterGap, filterY, competitionW, 28);
    ui->comboBoxStatus->setGeometry(margin + searchW + filterGap + competitionW + filterGap,
                                    filterY, statusW, 28);
    ui->comboBoxTrier->setGeometry(margin + searchW + filterGap + competitionW + filterGap + statusW + filterGap,
                                   filterY, sortW, 28);

    const int tableY = filterY + 34;
    const int paginationHeight = 30;
    const int tableHeight = qMax(150, contentHeight - (tableY - contentY) - paginationHeight - 14);
    ui->tableWidget->setGeometry(margin, tableY, qMax(400, listWidth - 2 * margin), tableHeight);

    const int buttonW = 25;
    const int buttonsTotal = 6 * buttonW;
    int x = margin + qMax(0, listWidth - 2 * margin - buttonsTotal);
    const int y = contentY + contentHeight - paginationHeight - 5;
    ui->btnPrev->setGeometry(x, y, buttonW, buttonW); x += buttonW;
    ui->btn1->setGeometry(x, y, buttonW, buttonW); x += buttonW;
    ui->btn2->setGeometry(x, y, buttonW, buttonW); x += buttonW;
    ui->btn3->setGeometry(x, y, buttonW, buttonW); x += buttonW;
    ui->btn4->setGeometry(x, y, buttonW, buttonW); x += buttonW;
    ui->btnNext->setGeometry(x, y, buttonW, buttonW);

    // La carte reste sous la liste, dans la même page, avec une largeur responsive.
    if (auto titre = ui->page->findChild<QLabel*>("titreCarteEquipesInline"))
        titre->setGeometry(20, contentY + contentHeight + 12, qMax(300, pageWidth - 220), 28);
    if (auto sousTitre = ui->page->findChild<QLabel*>("sousTitreCarteEquipesInline"))
        sousTitre->setGeometry(20, contentY + contentHeight + 40, qMax(300, pageWidth - 220), 20);
    if (auto carte = ui->page->findChild<QWidget*>("carteEquipesInline")) {
        const int mapY = contentY + contentHeight + 64;
        const int mapWidth = qMax(500, pageWidth - 40);
        const int mapHeight = 560;
        carte->setGeometry(10, mapY, mapWidth, mapHeight);
        carte->setMinimumHeight(mapHeight);
        ui->page->setMinimumHeight(mapY + mapHeight + 55);
    }
    if (auto actualiser = ui->page->findChild<QPushButton*>("btnActualiserCarteEquipes"))
        actualiser->setGeometry(qMax(20, pageWidth - 155), contentY + contentHeight + 10, 125, 34);
}

void GestionEquipes::initialiserPanneauDroit()
{
    QWidget *page = ui->page;
    panneauDroit = new QFrame(page);
    panneauDroit->setObjectName("panneauDroitEquipes");
    panneauDroit->setGeometry(780, 210, 320, 441);
    panneauDroit->setStyleSheet(
        "QFrame#panneauDroitEquipes { background:#FFFFFF; border:1px solid #DCE5F0; border-radius:12px; }"
        "QLabel { border:0; }"
        "QLineEdit, QComboBox { min-height:28px; padding:3px 7px; border:1px solid #CBD5E1; border-radius:5px; background:#FFFFFF; }"
        "QPushButton { min-height:29px; border-radius:5px; padding:4px 8px; }"
        );

    // Le contenu est défilable : les trois blocs restent dans le panneau fixe.
    QVBoxLayout *outer = new QVBoxLayout(panneauDroit);
    outer->setContentsMargins(5, 5, 5, 5);
    QScrollArea *scroll = new QScrollArea(panneauDroit);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scroll->setStyleSheet("QScrollArea { background:transparent; border:0; } QScrollBar:vertical { width:9px; background:#F1F5F9; } QScrollBar::handle:vertical { background:#94A3B8; border-radius:4px; min-height:25px; }");
    QWidget *contenu = new QWidget;
    QVBoxLayout *layout = new QVBoxLayout(contenu);
    layout->setContentsMargins(8, 7, 8, 7);
    layout->setSpacing(7);

    // Le Smart Team Advisor est placé dans le panneau droit, pas dans le menu latéral.
    ui->btnSmartAdvisor = new QPushButton("✨  Ouvrir Smart Team Advisor", contenu);
    ui->btnSmartAdvisor->setObjectName("btnSmartAdvisorRight");
    ui->btnSmartAdvisor->setMinimumHeight(40);
    ui->btnSmartAdvisor->setStyleSheet(
        "QPushButton#btnSmartAdvisorRight{background:#EEF2FF;color:#3730A3;"
        "border:1px solid #C7D2FE;border-radius:8px;font-weight:700;padding:8px;}"
        "QPushButton#btnSmartAdvisorRight:hover{background:#E0E7FF;border-color:#818CF8;}"
    );
    layout->addWidget(ui->btnSmartAdvisor);

    QPushButton *btnProximity = new QPushButton("🧭  Accueil & trajet", contenu);
    btnProximity->setObjectName("btnTeamProximity");
    btnProximity->setMinimumHeight(40);
    btnProximity->setStyleSheet(
        "QPushButton#btnTeamProximity{background:#FFF7ED;color:#9A3412;"
        "border:1px solid #FED7AA;border-radius:8px;font-weight:700;padding:8px;}"
        "QPushButton#btnTeamProximity:hover{background:#FFEDD5;border-color:#FB923C;}"
    );
    layout->addWidget(btnProximity);
    connect(btnProximity, &QPushButton::clicked, this, &GestionEquipes::ouvrirGuideAccueil);

    QPushButton *btnPorte = new QPushButton("🚪  Porte d'accueil (Arduino)", contenu);
    btnPorte->setObjectName("btnPorteAccueil");
    btnPorte->setMinimumHeight(40);
    btnPorte->setStyleSheet(
        "QPushButton#btnPorteAccueil{background:#F0FDF4;color:#166534;"
        "border:1px solid #BBF7D0;border-radius:8px;font-weight:700;padding:8px;}"
        "QPushButton#btnPorteAccueil:hover{background:#DCFCE7;border-color:#4ADE80;}"
    );
    layout->addWidget(btnPorte);
    connect(btnPorte, &QPushButton::clicked, this, &GestionEquipes::ouvrirPorteAccueil);

    QPushButton *btnRapportPDF = new QPushButton("🪪  Générer les badges PDF", contenu);
    btnRapportPDF->setObjectName("btnRapportPDF");
    btnRapportPDF->setMinimumHeight(40);
    btnRapportPDF->setStyleSheet(
        "QPushButton#btnRapportPDF{background:#0F766E;color:white;border:0;"
        "border-radius:8px;font-weight:700;padding:8px;}"
        "QPushButton#btnRapportPDF:hover{background:#115E59;}"
    );
    layout->addWidget(btnRapportPDF);
    connect(btnRapportPDF, &QPushButton::clicked, this, &GestionEquipes::genererRapportPDF);

    QLabel *titreAjout = new QLabel("＋  Ajouter une équipe", contenu);
    titreAjout->setStyleSheet("font-size:15px;font-weight:700;color:#1E293B;");
    layout->addWidget(titreAjout);

    QLabel *lblNomEquipe = new QLabel("Nom de l'équipe :", contenu);
    lblNomEquipe->setStyleSheet("font-weight:600;color:#334155;padding-top:3px;");
    layout->addWidget(lblNomEquipe);
    editNomEquipe = new QLineEdit(contenu);
    editNomEquipe->setPlaceholderText("Exemple : Team Phoenix");
    editNomEquipe->setToolTip("Exemple : Team Phoenix. Les chiffres ne sont pas autorisés.");
    comboNouvelleCompetition = new QComboBox(contenu);
    comboNouvelleCompetition->setPlaceholderText("Choisir une compétition");
    comboNouvelleVille = new QComboBox(contenu);
    comboNouvelleVille->setObjectName("comboNouvelleVille");
    remplirComboVilles(comboNouvelleVille);
    editDateEquipe = new QLineEdit(QDate::currentDate().toString("dd/MM/yyyy"), contenu);
    editDateEquipe->setPlaceholderText("Date d'inscription (JJ/MM/AAAA)");
    editDateEquipe->setToolTip("La date doit être valide et ne peut pas être dans le futur.");
    layout->addWidget(editNomEquipe);
    layout->addWidget(comboNouvelleCompetition);
    layout->addWidget(new QLabel("Ville de l'équipe :", contenu));
    layout->addWidget(comboNouvelleVille);
    layout->addWidget(editDateEquipe);

    // Chef et membres : le chef est choisi après l'inscription des participants.
    QLabel *lblChefAjout = new QLabel("👑  Chef : à définir après inscription", contenu);
    QLabel *lblMembresAjout = new QLabel("👥  Membres : 0 / 4", contenu);
    QLabel *lblStatutAjout = new QLabel("●  Statut : Incomplète", contenu);
    lblStatutAjout->setObjectName("lblStatutNouvelleEquipe");
    lblChefAjout->setStyleSheet("color:#475569;padding:2px;");
    lblMembresAjout->setStyleSheet("color:#475569;padding:2px;");
    lblStatutAjout->setStyleSheet("color:#D97706;font-weight:600;padding:2px;");
    layout->addWidget(lblChefAjout);
    layout->addWidget(lblMembresAjout);
    layout->addWidget(lblStatutAjout);

    // La capacité provient de la compétition choisie (NB_MAX_MEMBRES), sans modifier le schéma.
    connect(comboNouvelleCompetition, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this, lblMembresAjout](int index) {
                Q_UNUSED(index);
                // Le compteur du formulaire d'ajout reste toujours à 0 / 4.
                lblMembresAjout->setText("👥  Membres : 0 / 4");
            });

    QHBoxLayout *actionsAjout = new QHBoxLayout;
    QPushButton *btnSave = new QPushButton("✓  Enregistrer", contenu);
    QPushButton *btnEffacer = new QPushButton("Effacer", contenu);
    btnSave->setStyleSheet("QPushButton{background:#2563EB;color:white;font-weight:bold;padding:8px;border:0;border-radius:5px;} QPushButton:hover{background:#1D4ED8;}");
    btnEffacer->setStyleSheet("QPushButton{background:#F1F5F9;color:#334155;padding:8px;border:1px solid #CBD5E1;border-radius:5px;}");
    actionsAjout->addWidget(btnSave, 2);
    actionsAjout->addWidget(btnEffacer, 1);
    layout->addLayout(actionsAjout);
    connect(btnSave, &QPushButton::clicked, this, &GestionEquipes::on_btnAjouter_clicked);
    connect(btnEffacer, &QPushButton::clicked, this, [this, lblMembresAjout, lblStatutAjout]() {
        editNomEquipe->clear();
        editDateEquipe->setText(QDate::currentDate().toString("dd/MM/yyyy"));
        lblMembresAjout->setText("👥  Membres : 0 / 4");
        lblStatutAjout->setText("●  Statut : Incomplète");
        comboNouvelleCompetition->setCurrentIndex(-1);
        comboNouvelleVille->setCurrentIndex(0);
    });

    QFrame *separator1 = new QFrame(contenu);
    separator1->setFrameShape(QFrame::HLine);
    separator1->setStyleSheet("color:#E2E8F0;");
    layout->addWidget(separator1);

    QPushButton *btnStatsOuvrir = new QPushButton("📊  Statistiques", contenu);
    btnStatsOuvrir->setObjectName("btnStatsOuvrir");
    btnStatsOuvrir->setMinimumHeight(40);
    btnStatsOuvrir->setCursor(Qt::PointingHandCursor);
    btnStatsOuvrir->setStyleSheet(
        "QPushButton#btnStatsOuvrir{background:#EFF6FF;color:#1D4ED8;"
        "border:1px solid #BFDBFE;border-radius:8px;font-weight:700;padding:8px;}"
        "QPushButton#btnStatsOuvrir:hover{background:#DBEAFE;border-color:#60A5FA;}");
    layout->addWidget(btnStatsOuvrir);
    connect(btnStatsOuvrir, &QPushButton::clicked, this, &GestionEquipes::on_btnStatistiques_clicked);

    QFrame *separator2 = new QFrame(contenu);
    separator2->setFrameShape(QFrame::HLine);
    separator2->setStyleSheet("color:#E2E8F0;");
    layout->addWidget(separator2);
    QLabel *titreDetails = new QLabel("🔎  Détails de l'équipe sélectionnée", contenu);
    titreDetails->setStyleSheet("font-size:14px;font-weight:700;color:#1E293B;");
    layout->addWidget(titreDetails);

    auto addDetail = [contenu, layout](const QString &icon, const QString &initial, QLabel **target) {
        QHBoxLayout *line = new QHBoxLayout;
        QLabel *ico = new QLabel(icon, contenu);
        ico->setFixedWidth(23);
        ico->setStyleSheet("font-size:15px;");
        *target = new QLabel(initial, contenu);
        (*target)->setWordWrap(true);
        (*target)->setStyleSheet("color:#475569;padding:2px;");
        line->addWidget(ico); line->addWidget(*target,1);
        layout->addLayout(line);
    };
    addDetail("🏷️", "Nom : —", &lblDetailNom);
    addDetail("🏆", "Compétition : —", &lblDetailCompetition);
    addDetail("👑", "Chef : —", &lblDetailChef);
    addDetail("👥", "Membres : —", &lblDetailMembres);
    addDetail("📅", "Date : —", &lblDetailDate);
    addDetail("📍", "Ville : —", &lblDetailVille);
    addDetail("●", "Statut : —", &lblDetailStatut);

    layout->addStretch(1);
    scroll->setWidget(contenu);
    outer->addWidget(scroll);

    QSqlDatabase db = QSqlDatabase::database();
    if (db.isValid() && db.isOpen()) {
        QSqlQuery q(db);
        if (q.exec("SELECT ID_COMPETITION, NOM FROM COMPETITION ORDER BY NOM"))
            while (q.next()) comboNouvelleCompetition->addItem(q.value(1).toString(), q.value(0).toInt());
    }
    actualiserStatistiques();
}

void GestionEquipes::actualiserStatistiques()
{
    int actives = 0, enCours = 0, incompletes = 0;
    for (const Equipe &e : toutesLesEquipes) {
        if (e.statut == "Active") ++actives;
        else if (e.statut == "En cours") ++enCours;
        else ++incompletes;
    }
    if (lblStatTotal) {
        lblStatTotal->setText(QString::number(toutesLesEquipes.size()));
        lblStatActives->setText(QString::number(actives));
        lblStatCours->setText(QString::number(enCours));
        lblStatIncompletes->setText(QString::number(incompletes));
    }

    int membresInscrits = 0;
    for (const Equipe &e : toutesLesEquipes)
        membresInscrits += e.membres.section('/', 0, 0).toInt();
    if (ui->kpiTotal) ui->kpiTotal->setText(QString::number(toutesLesEquipes.size()));
    if (ui->kpiActives) ui->kpiActives->setText(QString::number(actives));
    if (ui->kpiMembres) ui->kpiMembres->setText(QString::number(membresInscrits));
    if (ui->kpiIncompletes) ui->kpiIncompletes->setText(QString::number(incompletes));

    if (QWidget *chartWidget =
        (dlgStatistiques ? dlgStatistiques->findChild<QWidget*>("barChartEquipes") : nullptr)) {
        auto *chart = static_cast<BarChartWidget*>(chartWidget);
        chart->setData(actives, incompletes);
    }

    if (QWidget *courbeWidget =
        (dlgStatistiques ? dlgStatistiques->findChild<QWidget*>("courbeChartEquipes") : nullptr)) {
        auto *courbe = static_cast<CourbeChartWidget*>(courbeWidget);

        QVector<int> values(6, 0);
        QStringList labels;

        QDate first = QDate::currentDate().addMonths(-5);

        for (int i = 0; i < 6; ++i)
            labels << first.addMonths(i).toString("MMM");

        for (const Equipe &e : toutesLesEquipes) {
            QDate d = QDate::fromString(e.date, "dd/MM/yyyy");
            if (!d.isValid())
                d = QDate::fromString(e.date, "yyyy-MM-dd");

            if (!d.isValid())
                continue;

            int offset = (d.year() - first.year()) * 12
                         + d.month() - first.month();

            if (offset >= 0 && offset < 6)
                ++values[offset];
        }

        courbe->setData(values, labels);
    }
}

void GestionEquipes::afficherDetailsEquipe(const Equipe &e)
{
    if (!lblDetailNom) return;
    lblDetailNom->setText("Nom : " + e.nom);
    lblDetailCompetition->setText("Compétition : " + e.competition);
    lblDetailChef->setText("Chef : " + e.chef);
    lblDetailMembres->setText("Membres : " + e.membres + (e.nomsMembres.isEmpty() ? "" : " (" + e.nomsMembres.join(", ") + ")"));
    lblDetailDate->setText("Date : " + e.date);
    lblDetailVille->setText("Ville : " + (e.ville.isEmpty() ? "Non renseignée" : e.ville));
    lblDetailStatut->setText("Statut : " + e.statut);
}

void GestionEquipes::chargerPage(int page) {
    const int itemsPerPage = 8;
    const int totalPages = qMax(1, (toutesLesEquipes.size() + itemsPerPage - 1) / itemsPerPage);
    if (page < 1 || page > totalPages) return;
    currentPage = page;
    actualiserStatistiques();

    const int startIndex = (currentPage - 1) * itemsPerPage;
    const int endIndex = qMin(startIndex + itemsPerPage, toutesLesEquipes.size());
    const int currentCount = qMax(0, endIndex - startIndex);

    ui->tableWidget->setRowCount(currentCount);
    equipesAffichees.clear();

    for (int i = 0; i < currentCount; ++i) {
        Equipe eq = toutesLesEquipes[startIndex + i];
        equipesAffichees.append(eq);

        QLabel *lblNom = new QLabel(eq.nom);
        lblNom->setStyleSheet("color: #1E293B; font-weight: bold; padding-left: 5px;");
        ui->tableWidget->setCellWidget(i, 0, lblNom);

        QLabel *lblComp = new QLabel(eq.competition);
        lblComp->setStyleSheet("color: #475569; padding-left: 5px;");
        ui->tableWidget->setCellWidget(i, 1, lblComp);

        QLabel *lblChef = new QLabel(eq.chef);
        lblChef->setStyleSheet("color: #475569; padding-left: 5px;");
        ui->tableWidget->setCellWidget(i, 2, lblChef);

        QWidget *membresWidget = new QWidget();
        QHBoxLayout *membresLayout = new QHBoxLayout(membresWidget);
        QLabel *lblMembres = new QLabel(eq.membres);
        lblMembres->setToolTip(eq.nomsMembres.isEmpty() ? "Aucun membre" : eq.nomsMembres.join("\n"));
        lblMembres->setStyleSheet("color: #475569; font-weight: bold; min-width: 35px;");

        QProgressBar *progressBar = new QProgressBar();
        progressBar->setRange(0, qMax(1, eq.maxMembres));
        progressBar->setValue(eq.membres.section('/', 0, 0).toInt());
        progressBar->setTextVisible(false);
        progressBar->setStyleSheet("QProgressBar { border: none; background: #F1F5F9; border-radius: 3px; max-height: 8px; } QProgressBar::chunk { background-color: #2563EB; border-radius: 3px; }");

        membresLayout->addWidget(lblMembres);
        membresLayout->addWidget(progressBar);
        membresLayout->setContentsMargins(2, 0, 5, 0);
        ui->tableWidget->setCellWidget(i, 3, membresWidget);

        QLabel *lblDate = new QLabel(eq.date);
        lblDate->setStyleSheet("color: #475569; padding-left: 5px;");
        ui->tableWidget->setCellWidget(i, 4, lblDate);

        QLabel *lblStatut = new QLabel(eq.statut);
        if (eq.statut == "Active") {
            lblStatut->setStyleSheet("color: #10B981; font-weight: bold; padding-left: 5px;");
        } else if (eq.statut == "En cours") {
            lblStatut->setStyleSheet("color: #2563EB; font-weight: bold; padding-left: 5px;");
        } else {
            lblStatut->setStyleSheet("color: #F59E0B; font-weight: bold; padding-left: 5px;");
        }
        ui->tableWidget->setCellWidget(i, 5, lblStatut);

        QPushButton *btnEdit = new QPushButton("✏️", this);
        btnEdit->setToolTip("Modifier cette équipe");
        btnEdit->setStyleSheet("background-color: #FEF3C7; color: #D97706; border: none; border-radius: 4px; padding: 4px; font-size: 14px; margin-right: 4px;");

        QPushButton *btnChef = new QPushButton("👑", this);
        btnChef->setToolTip("Gestion du chef d'équipe");
        btnChef->setStyleSheet("background-color: #FEF3C7; color: #D97706; border: none; border-radius: 4px; padding: 4px; font-size: 14px;");

        QPushButton *btnDelete = new QPushButton("🗑️", this);
        btnDelete->setToolTip("Supprimer cette équipe");
        btnDelete->setStyleSheet("background-color: #FEE2E2; color: #EF4444; border: none; border-radius: 4px; padding: 4px; font-size: 14px;");
        QWidget *actionsWidget = new QWidget();
        QHBoxLayout *actionsLayout = new QHBoxLayout(actionsWidget);
        actionsLayout->addWidget(btnEdit);
        actionsLayout->addWidget(btnChef);
        actionsLayout->addWidget(btnDelete);
        actionsLayout->setAlignment(Qt::AlignCenter);
        actionsLayout->setContentsMargins(0, 0, 0, 0);
        actionsWidget->setLayout(actionsLayout);

        ui->tableWidget->setCellWidget(i, 6, actionsWidget);
        connect(btnChef, &QPushButton::clicked, this, [this, eq]() {
            ouvrirGestionChef(eq.idEquipe);
        });
connect(btnEdit, &QPushButton::clicked, this, [=]() {
            QDialog editDialog(this);
            editDialog.setWindowTitle("Modifier l'équipe");
            editDialog.setFixedSize(460, 390);

            QVBoxLayout *mainLayout = new QVBoxLayout(&editDialog);
            mainLayout->setContentsMargins(12, 12, 12, 12);
            mainLayout->setSpacing(8);
            QFormLayout *formLayout = new QFormLayout();
            formLayout->setVerticalSpacing(6);

            QLineEdit *txtNom = new QLineEdit(eq.nom, &editDialog);
            QComboBox *comboCompetition = new QComboBox(&editDialog);
            QComboBox *comboVille = new QComboBox(&editDialog);
            remplirComboVilles(comboVille);
            QLineEdit *txtDate = new QLineEdit(eq.date, &editDialog);
            QSqlQuery villeActuelleQuery(QSqlDatabase::database());
            if (villeActuelleQuery.prepare("SELECT VILLE FROM EQUIPE WHERE ID_EQUIPE = ?")) {
                villeActuelleQuery.addBindValue(eq.idEquipe);
                if (villeActuelleQuery.exec() && villeActuelleQuery.next())
                    remplirComboVilles(comboVille, villeActuelleQuery.value(0).toString());
            }
            txtNom->setPlaceholderText("Nom de l'équipe (lettres uniquement)");
            txtDate->setPlaceholderText("JJ/MM/AAAA");
            txtDate->setToolTip("Date valide, antérieure ou égale à aujourd'hui.");

            QSqlDatabase db = QSqlDatabase::database();

            // Afficher le nom de la compétition, tout en conservant son ID dans currentData().
            QSqlQuery competitionsQuery(db);
            if (!competitionsQuery.exec(
                    "SELECT ID_COMPETITION, NOM FROM COMPETITION ORDER BY NOM")) {
                QMessageBox::critical(this, "Erreur Oracle",
                                      "Impossible de charger les compétitions :\n" +
                                          competitionsQuery.lastError().text());
                return;
            }
            while (competitionsQuery.next()) {
                comboCompetition->addItem(
                    competitionsQuery.value(1).toString(),
                    competitionsQuery.value(0).toInt());
            }
            int indexCompetition = comboCompetition->findData(eq.idCompetition);
            if (indexCompetition >= 0)
                comboCompetition->setCurrentIndex(indexCompetition);
            formLayout->addRow("Nom de l'équipe :", txtNom);
            formLayout->addRow("Compétition :", comboCompetition);
            formLayout->addRow("Ville de l\u0027équipe :", comboVille);
            formLayout->addRow("Date d'inscription (JJ/MM/AAAA) :", txtDate);
            // Informations des membres : affichage uniquement
            // Affichage compact du nombre et de la liste des membres (lecture seule).
            QLabel *lblTitreMembres = new QLabel("Nombre de membres :", &editDialog);
            QPushButton *lblMembres = new QPushButton(
                QString("%1 / %2").arg(eq.nomsMembres.size()).arg(eq.maxMembres),
                &editDialog);
            lblMembres->setCursor(Qt::PointingHandCursor);
            lblMembres->setToolTip("Cliquer pour gérer les membres de cette équipe");
            lblMembres->setStyleSheet("QPushButton { color: #2563EB; font-weight: bold; border: 1px solid #BFDBFE; border-radius: 5px; padding: 5px 12px; background: #EFF6FF; } QPushButton:hover { background: #DBEAFE; }");

            QHBoxLayout *membresHeader = new QHBoxLayout();
            membresHeader->setContentsMargins(0, 2, 0, 2);
            membresHeader->setSpacing(8);
            membresHeader->addWidget(lblTitreMembres);
            membresHeader->addWidget(lblMembres);
            membresHeader->addStretch();

            QTextEdit *txtMembres = new QTextEdit(&editDialog);
            txtMembres->setReadOnly(true);
            txtMembres->setFixedHeight(65);
            txtMembres->setPlaceholderText("Aucun membre inscrit.");
            txtMembres->setPlainText(eq.nomsMembres.isEmpty()
                                         ? "Aucun membre inscrit."
                                         : eq.nomsMembres.join("\n"));

            connect(lblMembres, &QPushButton::clicked, &editDialog,
                    [this, eq, lblMembres, txtMembres]() {
                        ouvrirGestionMembres(eq.idEquipe, eq.maxMembres, lblMembres, txtMembres);
                    });

            mainLayout->addLayout(formLayout);
            mainLayout->addLayout(membresHeader);
            mainLayout->addWidget(new QLabel("Liste des membres :", &editDialog));
            mainLayout->addWidget(txtMembres);

            QPushButton *btnEnregistrer = new QPushButton("Enregistrer les modifications", &editDialog);
            btnEnregistrer->setStyleSheet("background-color: #2563EB; color: white; font-weight: bold; padding: 8px; border-radius: 4px;");
            mainLayout->addWidget(btnEnregistrer);

            connect(btnEnregistrer, &QPushButton::clicked, &editDialog, &QDialog::accept);

            if (editDialog.exec() == QDialog::Accepted) {
                const QString nouveauNom = txtNom->text().trimmed();
                const int nouvelIdCompetition = comboCompetition->currentData().toInt();
                const QString nouvelleVille = comboVille->currentText();
                const QVariantMap nouvellesCoords = comboVille->currentData().toMap();
                const QDate dateInscription = QDate::fromString(txtDate->text().trimmed(), "dd/MM/yyyy");
                if (!nomValide(nouveauNom) || nouvelIdCompetition <= 0 || nouvellesCoords.isEmpty() || !dateInscription.isValid() || dateInscription > QDate::currentDate()) {
                    QMessageBox::warning(this, "Données invalides",
                                         "Nom invalide : lettres uniquement. Choisissez une compétition, une ville et une date valide non future (JJ/MM/AAAA).");
                    return;
                }

                QSqlDatabase db = QSqlDatabase::database();
                // Vérifier l'unicité du nom en ignorant la casse et les espaces.
                // Exclure l'équipe courante pour autoriser la conservation de son propre nom.
                QSqlQuery duplicateQuery(db);
                duplicateQuery.prepare(
                    "SELECT COUNT(*) FROM EQUIPE "
                    "WHERE UPPER(TRIM(NOM_EQUIPE)) = UPPER(TRIM(?)) "
                    "AND ID_EQUIPE <> ?");
                duplicateQuery.addBindValue(nouveauNom);
                duplicateQuery.addBindValue(eq.idEquipe);
                if (!duplicateQuery.exec() || !duplicateQuery.next()) {
                    QMessageBox::critical(this, "Erreur Oracle",
                                           "Impossible de vérifier l'unicité du nom :\\n" +
                                           duplicateQuery.lastError().text());
                    return;
                }
                if (duplicateQuery.value(0).toInt() > 0) {
                    QMessageBox::warning(this, "Nom déjà utilisé",
                                         "Ce nom d'équipe existe déjà. Veuillez choisir un autre nom.");
                    return;
                }

                QSqlQuery updateQuery(db);
                updateQuery.prepare(
                    "UPDATE EQUIPE SET NOM_EQUIPE = ?, "
                    "DATE_INSCRIPTION = TO_DATE(?, 'DD/MM/YYYY'), "
                    "ID_COMPETITION = ?, VILLE = ?, LATITUDE = ?, LONGITUDE = ? WHERE ID_EQUIPE = ?");
                updateQuery.addBindValue(nouveauNom);
                updateQuery.addBindValue(dateInscription.toString("dd/MM/yyyy"));
                updateQuery.addBindValue(nouvelIdCompetition);
                updateQuery.addBindValue(nouvelleVille);
                updateQuery.addBindValue(nouvellesCoords.value("latitude"));
                updateQuery.addBindValue(nouvellesCoords.value("longitude"));
                updateQuery.addBindValue(eq.idEquipe);

                if (!updateQuery.exec()) {
                    QMessageBox::critical(this, "Erreur Oracle", "Modification impossible :\n" + updateQuery.lastError().text());
                    return;
                }
                if (!chargerEquipesDepuisOracle()) {
                    QMessageBox::warning(this, "Oracle", "La modification est enregistrée, mais le rechargement a échoué.");
                    return;
                }
                filtrerParComboBox();
                QMessageBox::information(this, "Succès", "L'équipe a été modifiée dans Oracle.");
            }
        });

        connect(btnDelete, &QPushButton::clicked, this, [=]() {
            QMessageBox::StandardButton reply;
            reply = QMessageBox::question(this, "Confirmation", "Voulez-vous vraiment supprimer cette équipe ?",
                                          QMessageBox::Yes|QMessageBox::No);
            if (reply == QMessageBox::Yes) {
                QSqlDatabase db = QSqlDatabase::database();
                QSqlQuery countQuery(db);
                countQuery.prepare("SELECT COUNT(*) FROM PARTICIPANT WHERE ID_EQUIPE = ?");
                countQuery.addBindValue(eq.idEquipe);
                if (!countQuery.exec() || !countQuery.next()) {
                    QMessageBox::critical(this, "Erreur Oracle", "Impossible de vérifier les participants liés à cette équipe.\n" + countQuery.lastError().text());
                    return;
                }
                if (countQuery.value(0).toInt() > 0) {
                    QMessageBox::warning(this, "Suppression impossible",
                                         "Cette équipe possède des participants. Supprimez ou réaffectez d'abord ces participants.");
                    return;
                }
                QSqlQuery deleteQuery(db);
                deleteQuery.prepare("DELETE FROM EQUIPE WHERE ID_EQUIPE = ?");
                deleteQuery.addBindValue(eq.idEquipe);
                if (!deleteQuery.exec()) {
                    QMessageBox::critical(this, "Erreur Oracle", "Suppression impossible :\n" + deleteQuery.lastError().text());
                    return;
                }
                if (!chargerEquipesDepuisOracle()) {
                    QMessageBox::warning(this, "Oracle", "La suppression est effectuée, mais le rechargement a échoué.");
                    return;
                }
                filtrerParComboBox();
                QMessageBox::information(this, "Succès", "L'équipe a été supprimée d'Oracle.");
            }
        });
    }
}

void GestionEquipes::onTeamSelected(int row, int column)
{
    Q_UNUSED(column);
    if (row < 0 || row >= equipesAffichees.size()) return;
    afficherDetailsEquipe(equipesAffichees.at(row));
}


void GestionEquipes::on_btnAjouter_clicked()
{
    if (!editNomEquipe || !comboNouvelleCompetition || !editDateEquipe || !comboNouvelleVille) return;
    const QString nom = editNomEquipe->text().trimmed();
    const int idCompetition = comboNouvelleCompetition->currentData().toInt();
    const QDate dateInscription = QDate::fromString(editDateEquipe->text().trimmed(), "dd/MM/yyyy");
    const QString ville = comboNouvelleVille->currentText();
    const QVariantMap coords = comboNouvelleVille->currentData().toMap();

    if (!nomValide(nom) || idCompetition <= 0 || coords.isEmpty() || !dateInscription.isValid() || dateInscription > QDate::currentDate()) {
        QMessageBox::warning(this, "Données invalides",
                             "Nom invalide : lettres uniquement. Choisissez une compétition, une ville et une date valide non future (JJ/MM/AAAA).");
        return;
    }

    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isValid() || !db.isOpen()) {
        QMessageBox::critical(this, "Oracle", "La connexion Oracle est indisponible.");
        return;
    }

    // Refuser un nom déjà utilisé (comparaison insensible à la casse et aux espaces).
    QSqlQuery duplicateQuery(db);
    duplicateQuery.prepare(
        "SELECT COUNT(*) FROM EQUIPE "
        "WHERE UPPER(TRIM(NOM_EQUIPE)) = UPPER(TRIM(?))");
    duplicateQuery.addBindValue(nom);
    if (!duplicateQuery.exec() || !duplicateQuery.next()) {
        QMessageBox::critical(this, "Erreur Oracle",
                              "Impossible de vérifier l'unicité du nom :\\n" +
                              duplicateQuery.lastError().text());
        return;
    }
    if (duplicateQuery.value(0).toInt() > 0) {
        QMessageBox::warning(this, "Nom déjà utilisé",
                             "Ce nom d'équipe existe déjà. Veuillez choisir un autre nom.");
        return;
    }

    QSqlQuery insertQuery(db);
    insertQuery.prepare(
        "INSERT INTO EQUIPE (ID_EQUIPE, NOM_EQUIPE, DATE_INSCRIPTION, ID_COMPETITION, ID_CHEF, VILLE, LATITUDE, LONGITUDE) "
        "VALUES ((SELECT NVL(MAX(ID_EQUIPE), 0) + 1 FROM EQUIPE), ?, TO_DATE(?, 'DD/MM/YYYY'), ?, NULL, ?, ?, ?)");
    insertQuery.addBindValue(nom);
    insertQuery.addBindValue(dateInscription.toString("dd/MM/yyyy"));
    insertQuery.addBindValue(idCompetition);
    insertQuery.addBindValue(ville);
    insertQuery.addBindValue(coords.value("latitude"));
    insertQuery.addBindValue(coords.value("longitude"));

    if (!insertQuery.exec()) {
        QMessageBox::critical(this, "Erreur Oracle", "Ajout impossible :\n" + insertQuery.lastError().text());
        return;
    }
    if (!chargerEquipesDepuisOracle()) {
        QMessageBox::warning(this, "Oracle", "Équipe ajoutée, mais actualisation impossible.");
        return;
    }
    editNomEquipe->clear();
    editDateEquipe->setText(QDate::currentDate().toString("dd/MM/yyyy"));
    comboNouvelleVille->setCurrentIndex(0);
    chargerPage(1);
    actualiserStatistiques();
    QMessageBox::information(this, "Succès", "L'équipe a été ajoutée dans Oracle.");
}

void GestionEquipes::filtrerEquipes(const QString &text) {
    if (text.isEmpty()) {
        chargerPage(currentPage);
        return;
    }

    QList<Equipe> equipesFiltrees;
    for (int i = 0; i < toutesLesEquipes.size(); ++i) {
        const Equipe &eq = toutesLesEquipes.at(i);
        // Recherche uniquement sur le nom de l'équipe (majuscules/minuscules indifférentes).
        if (eq.nom.contains(text.trimmed(), Qt::CaseInsensitive)) {
            equipesFiltrees.append(eq);
        }
    }

    ui->tableWidget->setRowCount(equipesFiltrees.size());
    equipesAffichees = equipesFiltrees;

    for (int i = 0; i < equipesFiltrees.size(); ++i) {
        Equipe eq = equipesFiltrees[i];

        QLabel *lblNom = new QLabel(eq.nom);
        lblNom->setStyleSheet("color: #1E293B; font-weight: bold; padding-left: 5px;");
        ui->tableWidget->setCellWidget(i, 0, lblNom);

        QLabel *lblComp = new QLabel(eq.competition);
        lblComp->setStyleSheet("color: #475569; padding-left: 5px;");
        ui->tableWidget->setCellWidget(i, 1, lblComp);

        QLabel *lblChef = new QLabel(eq.chef);
        lblChef->setStyleSheet("color: #475569; padding-left: 5px;");
        ui->tableWidget->setCellWidget(i, 2, lblChef);

        QWidget *membresWidget = new QWidget();
        QHBoxLayout *membresLayout = new QHBoxLayout(membresWidget);
        QLabel *lblMembres = new QLabel(eq.membres);
        lblMembres->setToolTip(eq.nomsMembres.isEmpty() ? "Aucun membre" : eq.nomsMembres.join("\n"));
        lblMembres->setStyleSheet("color: #475569; font-weight: bold; min-width: 35px;");

        QProgressBar *progressBar = new QProgressBar();
        progressBar->setRange(0, qMax(1, eq.maxMembres));
        progressBar->setValue(eq.membres.section('/', 0, 0).toInt());
        progressBar->setTextVisible(false);
        progressBar->setStyleSheet("QProgressBar { border: none; background: #F1F5F9; border-radius: 3px; max-height: 8px; } QProgressBar::chunk { background-color: #2563EB; border-radius: 3px; }");

        membresLayout->addWidget(lblMembres);
        membresLayout->addWidget(progressBar);
        membresLayout->setContentsMargins(2, 0, 5, 0);
        ui->tableWidget->setCellWidget(i, 3, membresWidget);

        QLabel *lblDate = new QLabel(eq.date);
        lblDate->setStyleSheet("color: #475569; padding-left: 5px;");
        ui->tableWidget->setCellWidget(i, 4, lblDate);

        QLabel *lblStatut = new QLabel(eq.statut);
        if (eq.statut == "Active") {
            lblStatut->setStyleSheet("color: #10B981; font-weight: bold; padding-left: 5px;");
        } else if (eq.statut == "En cours") {
            lblStatut->setStyleSheet("color: #2563EB; font-weight: bold; padding-left: 5px;");
        } else {
            lblStatut->setStyleSheet("color: #F59E0B; font-weight: bold; padding-left: 5px;");
        }
        ui->tableWidget->setCellWidget(i, 5, lblStatut);

        QPushButton *btnEdit = new QPushButton("✏️", this);
        btnEdit->setToolTip("Modifier cette équipe");
        btnEdit->setStyleSheet("background-color: #FEF3C7; color: #D97706; border: none; border-radius: 4px; padding: 4px; font-size: 14px; margin-right: 4px;");

        QPushButton *btnChef = new QPushButton("👑", this);
        btnChef->setToolTip("Gestion du chef d'équipe");
        btnChef->setStyleSheet("background-color: #FEF3C7; color: #D97706; border: none; border-radius: 4px; padding: 4px; font-size: 14px;");

        QPushButton *btnDelete = new QPushButton("🗑️", this);
        btnDelete->setToolTip("Supprimer cette équipe");
        btnDelete->setStyleSheet("background-color: #FEE2E2; color: #EF4444; border: none; border-radius: 4px; padding: 4px; font-size: 14px;");
        QWidget *actionsWidget = new QWidget();
        QHBoxLayout *actionsLayout = new QHBoxLayout(actionsWidget);
        actionsLayout->addWidget(btnEdit);
        actionsLayout->addWidget(btnChef);
        actionsLayout->addWidget(btnDelete);
        actionsLayout->setAlignment(Qt::AlignCenter);
        actionsLayout->setContentsMargins(0, 0, 0, 0);
        actionsWidget->setLayout(actionsLayout);

        ui->tableWidget->setCellWidget(i, 6, actionsWidget);
        connect(btnChef, &QPushButton::clicked, this, [this, eq]() {
            ouvrirGestionChef(eq.idEquipe);
        });
connect(btnEdit, &QPushButton::clicked, this, [=]() {
            QDialog editDialog(this);
            editDialog.setWindowTitle("Modifier l'équipe");
            editDialog.setFixedSize(460, 390);

            QVBoxLayout *mainLayout = new QVBoxLayout(&editDialog);
            mainLayout->setContentsMargins(12, 12, 12, 12);
            mainLayout->setSpacing(8);
            QFormLayout *formLayout = new QFormLayout();
            formLayout->setVerticalSpacing(6);

            QLineEdit *txtNom = new QLineEdit(eq.nom, &editDialog);
            QComboBox *comboCompetition = new QComboBox(&editDialog);
            QComboBox *comboVille = new QComboBox(&editDialog);
            remplirComboVilles(comboVille);
            QLineEdit *txtDate = new QLineEdit(eq.date, &editDialog);
            txtNom->setPlaceholderText("Nom de l'équipe (lettres uniquement)");
            txtDate->setPlaceholderText("JJ/MM/AAAA");
            txtDate->setToolTip("Date valide, antérieure ou égale à aujourd'hui.");
            QSqlQuery villeActuelleQuery(QSqlDatabase::database());
            villeActuelleQuery.prepare("SELECT VILLE FROM EQUIPE WHERE ID_EQUIPE = ?");
            villeActuelleQuery.addBindValue(eq.idEquipe);
            if (villeActuelleQuery.exec() && villeActuelleQuery.next())
                remplirComboVilles(comboVille, villeActuelleQuery.value(0).toString());

            QSqlDatabase db = QSqlDatabase::database();

            // Afficher le nom de la compétition, tout en conservant son ID dans currentData().
            QSqlQuery competitionsQuery(db);
            if (!competitionsQuery.exec(
                    "SELECT ID_COMPETITION, NOM FROM COMPETITION ORDER BY NOM")) {
                QMessageBox::critical(this, "Erreur Oracle",
                                      "Impossible de charger les compétitions :\n" +
                                          competitionsQuery.lastError().text());
                return;
            }
            while (competitionsQuery.next()) {
                comboCompetition->addItem(
                    competitionsQuery.value(1).toString(),
                    competitionsQuery.value(0).toInt());
            }
            int indexCompetition = comboCompetition->findData(eq.idCompetition);
            if (indexCompetition >= 0)
                comboCompetition->setCurrentIndex(indexCompetition);
            formLayout->addRow("Nom de l'équipe :", txtNom);
            formLayout->addRow("Compétition :", comboCompetition);
            formLayout->addRow("Ville de l'équipe :", comboVille);
            formLayout->addRow("Date d'inscription (JJ/MM/AAAA) :", txtDate);

            QLabel *lblTitreMembres = new QLabel("Nombre de membres :", &editDialog);
            QPushButton *lblMembres = new QPushButton(
                QString("%1 / %2").arg(eq.nomsMembres.size()).arg(eq.maxMembres),
                &editDialog);
            lblMembres->setCursor(Qt::PointingHandCursor);
            lblMembres->setToolTip("Cliquer pour gérer les membres de cette équipe");
            lblMembres->setStyleSheet("QPushButton { color: #2563EB; font-weight: bold; border: 1px solid #BFDBFE; border-radius: 5px; padding: 5px 12px; background: #EFF6FF; } QPushButton:hover { background: #DBEAFE; }");

            QHBoxLayout *membresHeader = new QHBoxLayout();
            membresHeader->setContentsMargins(0, 2, 0, 2);
            membresHeader->setSpacing(8);
            membresHeader->addWidget(lblTitreMembres);
            membresHeader->addWidget(lblMembres);
            membresHeader->addStretch();

            QTextEdit *txtMembres = new QTextEdit(&editDialog);
            txtMembres->setReadOnly(true);
            txtMembres->setFixedHeight(65);
            txtMembres->setPlainText(eq.nomsMembres.isEmpty()
                                         ? "Aucun membre inscrit."
                                         : eq.nomsMembres.join("\n"));

            connect(lblMembres, &QPushButton::clicked, &editDialog,
                    [this, eq, lblMembres, txtMembres]() {
                        ouvrirGestionMembres(eq.idEquipe, eq.maxMembres, lblMembres, txtMembres);
                    });

            mainLayout->addLayout(formLayout);
            mainLayout->addLayout(membresHeader);
            mainLayout->addWidget(new QLabel("Liste des membres :", &editDialog));
            mainLayout->addWidget(txtMembres);

            QPushButton *btnEnregistrer = new QPushButton("Enregistrer les modifications", &editDialog);
            btnEnregistrer->setStyleSheet("background-color: #2563EB; color: white; font-weight: bold; padding: 8px; border-radius: 4px;");
            mainLayout->addWidget(btnEnregistrer);

            connect(btnEnregistrer, &QPushButton::clicked, &editDialog, &QDialog::accept);

            if (editDialog.exec() == QDialog::Accepted) {
                const QString nouveauNom = txtNom->text().trimmed();
                const int nouvelIdCompetition = comboCompetition->currentData().toInt();
                const QString nouvelleVille = comboVille->currentText();
                const QVariantMap nouvellesCoords = comboVille->currentData().toMap();
                const QDate dateInscription = QDate::fromString(txtDate->text().trimmed(), "dd/MM/yyyy");
                if (!nomValide(nouveauNom) || nouvelIdCompetition <= 0 || !dateInscription.isValid() || dateInscription > QDate::currentDate() || nouvellesCoords.isEmpty()) {
                    QMessageBox::warning(this, "Données invalides",
                                         "Nom invalide : lettres uniquement. Choisissez une compétition et une date valide non future (JJ/MM/AAAA).");
                    return;
                }

                QSqlDatabase db = QSqlDatabase::database();
                // Vérifier l'unicité du nom en ignorant la casse et les espaces.
                // Exclure l'équipe courante pour autoriser la conservation de son propre nom.
                QSqlQuery duplicateQuery(db);
                duplicateQuery.prepare(
                    "SELECT COUNT(*) FROM EQUIPE "
                    "WHERE UPPER(TRIM(NOM_EQUIPE)) = UPPER(TRIM(?)) "
                    "AND ID_EQUIPE <> ?");
                duplicateQuery.addBindValue(nouveauNom);
                duplicateQuery.addBindValue(eq.idEquipe);
                if (!duplicateQuery.exec() || !duplicateQuery.next()) {
                    QMessageBox::critical(this, "Erreur Oracle",
                                           "Impossible de vérifier l'unicité du nom :\\n" +
                                           duplicateQuery.lastError().text());
                    return;
                }
                if (duplicateQuery.value(0).toInt() > 0) {
                    QMessageBox::warning(this, "Nom déjà utilisé",
                                         "Ce nom d'équipe existe déjà. Veuillez choisir un autre nom.");
                    return;
                }

                QSqlQuery updateQuery(db);
                updateQuery.prepare(
                    "UPDATE EQUIPE SET NOM_EQUIPE = ?, "
                    "DATE_INSCRIPTION = TO_DATE(?, 'DD/MM/YYYY'), "
                    "ID_COMPETITION = ?, VILLE = ?, LATITUDE = ?, LONGITUDE = ? WHERE ID_EQUIPE = ?");
                updateQuery.addBindValue(nouveauNom);
                updateQuery.addBindValue(dateInscription.toString("dd/MM/yyyy"));
                updateQuery.addBindValue(nouvelIdCompetition);
                updateQuery.addBindValue(nouvelleVille);
                updateQuery.addBindValue(nouvellesCoords.value("latitude"));
                updateQuery.addBindValue(nouvellesCoords.value("longitude"));
                updateQuery.addBindValue(eq.idEquipe);

                if (!updateQuery.exec()) {
                    QMessageBox::critical(this, "Erreur Oracle", "Modification impossible :\n" + updateQuery.lastError().text());
                    return;
                }
                if (!chargerEquipesDepuisOracle()) {
                    QMessageBox::warning(this, "Oracle", "La modification est enregistrée, mais le rechargement a échoué.");
                    return;
                }
                filtrerParComboBox();
                QMessageBox::information(this, "Succès", "L'équipe a été modifiée dans Oracle.");
            }
        });

        connect(btnDelete, &QPushButton::clicked, this, [=]() {
            QMessageBox::StandardButton reply;
            reply = QMessageBox::question(this, "Confirmation", "Voulez-vous vraiment supprimer cette équipe ?",
                                          QMessageBox::Yes|QMessageBox::No);
            if (reply == QMessageBox::Yes) {
                QSqlDatabase db = QSqlDatabase::database();
                QSqlQuery countQuery(db);
                countQuery.prepare("SELECT COUNT(*) FROM PARTICIPANT WHERE ID_EQUIPE = ?");
                countQuery.addBindValue(eq.idEquipe);
                if (!countQuery.exec() || !countQuery.next()) {
                    QMessageBox::critical(this, "Erreur Oracle", "Impossible de vérifier les participants liés à cette équipe.\n" + countQuery.lastError().text());
                    return;
                }
                if (countQuery.value(0).toInt() > 0) {
                    QMessageBox::warning(this, "Suppression impossible",
                                         "Cette équipe possède des participants. Supprimez ou réaffectez d'abord ces participants.");
                    return;
                }
                QSqlQuery deleteQuery(db);
                deleteQuery.prepare("DELETE FROM EQUIPE WHERE ID_EQUIPE = ?");
                deleteQuery.addBindValue(eq.idEquipe);
                if (!deleteQuery.exec()) {
                    QMessageBox::critical(this, "Erreur Oracle", "Suppression impossible :\n" + deleteQuery.lastError().text());
                    return;
                }
                if (!chargerEquipesDepuisOracle()) {
                    QMessageBox::warning(this, "Oracle", "La suppression est effectuée, mais le rechargement a échoué.");
                    return;
                }
                filtrerParComboBox();
                QMessageBox::information(this, "Succès", "L'équipe a été supprimée d'Oracle.");
            }
        });
    }
}

void GestionEquipes::filtrerParComboBox() {
    QString compFiltre = ui->comboBoxCompetition->currentText();
    QString statutFiltre = ui->comboBoxStatus->currentText();
    QString triFiltre = ui->comboBoxTrier->currentText();

    QList<Equipe> equipesFiltrees;
    for (int i = 0; i < toutesLesEquipes.size(); ++i) {
        const Equipe &eq = toutesLesEquipes.at(i);
        bool matchComp = (compFiltre == "Toutes" || eq.competition == compFiltre);
        bool matchStatut = (statutFiltre == "Tous" || eq.statut.toLower() == statutFiltre.toLower() || (statutFiltre == "Incomplète" && eq.statut == "Incomplète"));

        if (matchComp && matchStatut) {
            equipesFiltrees.append(eq);
        }
    }

    if (triFiltre == "Nom") {
        std::sort(equipesFiltrees.begin(), equipesFiltrees.end(), [](const Equipe &a, const Equipe &b) {
            return a.nom < b.nom;
        });
    } else if (triFiltre == "Membres") {
        std::sort(equipesFiltrees.begin(), equipesFiltrees.end(), [](const Equipe &a, const Equipe &b) {
            return a.membres.section('/', 0, 0).toInt() > b.membres.section('/', 0, 0).toInt();
        });
    } else if (triFiltre == "Date d'inscription") {
        std::sort(equipesFiltrees.begin(), equipesFiltrees.end(), [](const Equipe &a, const Equipe &b) {
            QDate dateA = QDate::fromString(a.date, "dd/MM/yyyy");
            QDate dateB = QDate::fromString(b.date, "dd/MM/yyyy");

            return dateA < dateB;
        });
    }

    ui->tableWidget->setRowCount(equipesFiltrees.size());
    equipesAffichees = equipesFiltrees;

    for (int i = 0; i < equipesFiltrees.size(); ++i) {
        Equipe eq = equipesFiltrees[i];

        QLabel *lblNom = new QLabel(eq.nom);
        lblNom->setStyleSheet("color: #1E293B; font-weight: bold; padding-left: 5px;");
        ui->tableWidget->setCellWidget(i, 0, lblNom);

        QLabel *lblComp = new QLabel(eq.competition);
        lblComp->setStyleSheet("color: #475569; padding-left: 5px;");
        ui->tableWidget->setCellWidget(i, 1, lblComp);

        QLabel *lblChef = new QLabel(eq.chef);
        lblChef->setStyleSheet("color: #475569; padding-left: 5px;");
        ui->tableWidget->setCellWidget(i, 2, lblChef);

        QWidget *membresWidget = new QWidget();
        QHBoxLayout *membresLayout = new QHBoxLayout(membresWidget);
        QLabel *lblMembres = new QLabel(eq.membres);
        lblMembres->setToolTip(eq.nomsMembres.isEmpty() ? "Aucun membre" : eq.nomsMembres.join("\n"));
        lblMembres->setStyleSheet("color: #475569; font-weight: bold; min-width: 35px;");

        QProgressBar *progressBar = new QProgressBar();
        progressBar->setRange(0, qMax(1, eq.maxMembres));
        progressBar->setValue(eq.membres.section('/', 0, 0).toInt());
        progressBar->setTextVisible(false);
        progressBar->setStyleSheet("QProgressBar { border: none; background: #F1F5F9; border-radius: 3px; max-height: 8px; } QProgressBar::chunk { background-color: #2563EB; border-radius: 3px; }");

        membresLayout->addWidget(lblMembres);
        membresLayout->addWidget(progressBar);
        membresLayout->setContentsMargins(2, 0, 5, 0);
        ui->tableWidget->setCellWidget(i, 3, membresWidget);

        QLabel *lblDate = new QLabel(eq.date);
        lblDate->setStyleSheet("color: #475569; padding-left: 5px;");
        ui->tableWidget->setCellWidget(i, 4, lblDate);

        QLabel *lblStatut = new QLabel(eq.statut);
        if (eq.statut == "Active") {
            lblStatut->setStyleSheet("color: #10B981; font-weight: bold; padding-left: 5px;");
        } else if (eq.statut == "En cours") {
            lblStatut->setStyleSheet("color: #2563EB; font-weight: bold; padding-left: 5px;");
        } else {
            lblStatut->setStyleSheet("color: #F59E0B; font-weight: bold; padding-left: 5px;");
        }
        ui->tableWidget->setCellWidget(i, 5, lblStatut);

        QPushButton *btnEdit = new QPushButton("✏️", this);
        btnEdit->setToolTip("Modifier cette équipe");
        btnEdit->setStyleSheet("background-color: #FEF3C7; color: #D97706; border: none; border-radius: 4px; padding: 4px; font-size: 14px; margin-right: 4px;");

        QPushButton *btnChef = new QPushButton("👑", this);
        btnChef->setToolTip("Gestion du chef d'équipe");
        btnChef->setStyleSheet("background-color: #FEF3C7; color: #D97706; border: none; border-radius: 4px; padding: 4px; font-size: 14px;");

        QPushButton *btnDelete = new QPushButton("🗑️", this);
        btnDelete->setToolTip("Supprimer cette équipe");
        btnDelete->setStyleSheet("background-color: #FEE2E2; color: #EF4444; border: none; border-radius: 4px; padding: 4px; font-size: 14px;");
        QWidget *actionsWidget = new QWidget();
        QHBoxLayout *actionsLayout = new QHBoxLayout(actionsWidget);
        actionsLayout->addWidget(btnEdit);
        actionsLayout->addWidget(btnChef);
        actionsLayout->addWidget(btnDelete);
        actionsLayout->setAlignment(Qt::AlignCenter);
        actionsLayout->setContentsMargins(0, 0, 0, 0);
        actionsWidget->setLayout(actionsLayout);

        ui->tableWidget->setCellWidget(i, 6, actionsWidget);
        connect(btnChef, &QPushButton::clicked, this, [this, eq]() {
            ouvrirGestionChef(eq.idEquipe);
        });
connect(btnEdit, &QPushButton::clicked, this, [=]() {
            QDialog editDialog(this);
            editDialog.setWindowTitle("Modifier l'équipe");
            editDialog.setFixedSize(460, 390);

            QVBoxLayout *mainLayout = new QVBoxLayout(&editDialog);
            mainLayout->setContentsMargins(12, 12, 12, 12);
            mainLayout->setSpacing(8);
            QFormLayout *formLayout = new QFormLayout();
            formLayout->setVerticalSpacing(6);

            QLineEdit *txtNom = new QLineEdit(eq.nom, &editDialog);
            QComboBox *comboCompetition = new QComboBox(&editDialog);
            QComboBox *comboVille = new QComboBox(&editDialog);
            remplirComboVilles(comboVille);
            QLineEdit *txtDate = new QLineEdit(eq.date, &editDialog);
            txtNom->setPlaceholderText("Nom de l'équipe (lettres uniquement)");
            txtDate->setPlaceholderText("JJ/MM/AAAA");
            txtDate->setToolTip("Date valide, antérieure ou égale à aujourd'hui.");
            QSqlQuery villeActuelleQuery(QSqlDatabase::database());
            villeActuelleQuery.prepare("SELECT VILLE FROM EQUIPE WHERE ID_EQUIPE = ?");
            villeActuelleQuery.addBindValue(eq.idEquipe);
            if (villeActuelleQuery.exec() && villeActuelleQuery.next())
                remplirComboVilles(comboVille, villeActuelleQuery.value(0).toString());

            QSqlDatabase db = QSqlDatabase::database();

            // Afficher le nom de la compétition, tout en conservant son ID dans currentData().
            QSqlQuery competitionsQuery(db);
            if (!competitionsQuery.exec(
                    "SELECT ID_COMPETITION, NOM FROM COMPETITION ORDER BY NOM")) {
                QMessageBox::critical(this, "Erreur Oracle",
                                      "Impossible de charger les compétitions :\n" +
                                          competitionsQuery.lastError().text());
                return;
            }
            while (competitionsQuery.next()) {
                comboCompetition->addItem(
                    competitionsQuery.value(1).toString(),
                    competitionsQuery.value(0).toInt());
            }
            int indexCompetition = comboCompetition->findData(eq.idCompetition);
            if (indexCompetition >= 0)
                comboCompetition->setCurrentIndex(indexCompetition);
            formLayout->addRow("Nom de l'équipe :", txtNom);
            formLayout->addRow("Compétition :", comboCompetition);
            formLayout->addRow("Ville de l'équipe :", comboVille);
            formLayout->addRow("Date d'inscription (JJ/MM/AAAA) :", txtDate);

            QLabel *lblTitreMembres = new QLabel("Nombre de membres :", &editDialog);
            QPushButton *lblMembres = new QPushButton(
                QString("%1 / %2").arg(eq.nomsMembres.size()).arg(eq.maxMembres),
                &editDialog);
            lblMembres->setCursor(Qt::PointingHandCursor);
            lblMembres->setToolTip("Cliquer pour gérer les membres de cette équipe");
            lblMembres->setStyleSheet("QPushButton { color: #2563EB; font-weight: bold; border: 1px solid #BFDBFE; border-radius: 5px; padding: 5px 12px; background: #EFF6FF; } QPushButton:hover { background: #DBEAFE; }");

            QHBoxLayout *membresHeader = new QHBoxLayout();
            membresHeader->setContentsMargins(0, 2, 0, 2);
            membresHeader->setSpacing(8);
            membresHeader->addWidget(lblTitreMembres);
            membresHeader->addWidget(lblMembres);
            membresHeader->addStretch();

            QTextEdit *txtMembres = new QTextEdit(&editDialog);
            txtMembres->setReadOnly(true);
            txtMembres->setFixedHeight(65);
            txtMembres->setPlainText(eq.nomsMembres.isEmpty()
                                         ? "Aucun membre inscrit."
                                         : eq.nomsMembres.join("\n"));

            connect(lblMembres, &QPushButton::clicked, &editDialog,
                    [this, eq, lblMembres, txtMembres]() {
                        ouvrirGestionMembres(eq.idEquipe, eq.maxMembres, lblMembres, txtMembres);
                    });

            mainLayout->addLayout(formLayout);
            mainLayout->addLayout(membresHeader);
            mainLayout->addWidget(new QLabel("Liste des membres :", &editDialog));
            mainLayout->addWidget(txtMembres);

            QPushButton *btnEnregistrer = new QPushButton("Enregistrer les modifications", &editDialog);
            btnEnregistrer->setStyleSheet("background-color: #2563EB; color: white; font-weight: bold; padding: 8px; border-radius: 4px;");
            mainLayout->addWidget(btnEnregistrer);

            connect(btnEnregistrer, &QPushButton::clicked, &editDialog, &QDialog::accept);

            if (editDialog.exec() == QDialog::Accepted) {
                const QString nouveauNom = txtNom->text().trimmed();
                const int nouvelIdCompetition = comboCompetition->currentData().toInt();
                const QString nouvelleVille = comboVille->currentText();
                const QVariantMap nouvellesCoords = comboVille->currentData().toMap();
                const QDate dateInscription = QDate::fromString(txtDate->text().trimmed(), "dd/MM/yyyy");
                if (!nomValide(nouveauNom) || nouvelIdCompetition <= 0 || !dateInscription.isValid() || dateInscription > QDate::currentDate() || nouvellesCoords.isEmpty()) {
                    QMessageBox::warning(this, "Données invalides",
                                         "Nom invalide : lettres uniquement. Choisissez une compétition et une date valide non future (JJ/MM/AAAA).");
                    return;
                }

                QSqlDatabase db = QSqlDatabase::database();
                // Vérifier l'unicité du nom en ignorant la casse et les espaces.
                // Exclure l'équipe courante pour autoriser la conservation de son propre nom.
                QSqlQuery duplicateQuery(db);
                duplicateQuery.prepare(
                    "SELECT COUNT(*) FROM EQUIPE "
                    "WHERE UPPER(TRIM(NOM_EQUIPE)) = UPPER(TRIM(?)) "
                    "AND ID_EQUIPE <> ?");
                duplicateQuery.addBindValue(nouveauNom);
                duplicateQuery.addBindValue(eq.idEquipe);
                if (!duplicateQuery.exec() || !duplicateQuery.next()) {
                    QMessageBox::critical(this, "Erreur Oracle",
                                           "Impossible de vérifier l'unicité du nom :\\n" +
                                           duplicateQuery.lastError().text());
                    return;
                }
                if (duplicateQuery.value(0).toInt() > 0) {
                    QMessageBox::warning(this, "Nom déjà utilisé",
                                         "Ce nom d'équipe existe déjà. Veuillez choisir un autre nom.");
                    return;
                }

                QSqlQuery updateQuery(db);
                updateQuery.prepare(
                    "UPDATE EQUIPE SET NOM_EQUIPE = ?, "
                    "DATE_INSCRIPTION = TO_DATE(?, 'DD/MM/YYYY'), "
                    "ID_COMPETITION = ?, VILLE = ?, LATITUDE = ?, LONGITUDE = ? WHERE ID_EQUIPE = ?");
                updateQuery.addBindValue(nouveauNom);
                updateQuery.addBindValue(dateInscription.toString("dd/MM/yyyy"));
                updateQuery.addBindValue(nouvelIdCompetition);
                updateQuery.addBindValue(nouvelleVille);
                updateQuery.addBindValue(nouvellesCoords.value("latitude"));
                updateQuery.addBindValue(nouvellesCoords.value("longitude"));
                updateQuery.addBindValue(eq.idEquipe);

                if (!updateQuery.exec()) {
                    QMessageBox::critical(this, "Erreur Oracle", "Modification impossible :\n" + updateQuery.lastError().text());
                    return;
                }
                if (!chargerEquipesDepuisOracle()) {
                    QMessageBox::warning(this, "Oracle", "La modification est enregistrée, mais le rechargement a échoué.");
                    return;
                }
                filtrerParComboBox();
                QMessageBox::information(this, "Succès", "L'équipe a été modifiée dans Oracle.");
            }
        });

        connect(btnDelete, &QPushButton::clicked, this, [=]() {
            QMessageBox::StandardButton reply;
            reply = QMessageBox::question(this, "Confirmation", "Voulez-vous vraiment supprimer cette équipe ?",
                                          QMessageBox::Yes|QMessageBox::No);
            if (reply == QMessageBox::Yes) {
                QSqlDatabase db = QSqlDatabase::database();
                QSqlQuery countQuery(db);
                countQuery.prepare("SELECT COUNT(*) FROM PARTICIPANT WHERE ID_EQUIPE = ?");
                countQuery.addBindValue(eq.idEquipe);
                if (!countQuery.exec() || !countQuery.next()) {
                    QMessageBox::critical(this, "Erreur Oracle", "Impossible de vérifier les participants liés à cette équipe.\n" + countQuery.lastError().text());
                    return;
                }
                if (countQuery.value(0).toInt() > 0) {
                    QMessageBox::warning(this, "Suppression impossible",
                                         "Cette équipe possède des participants. Supprimez ou réaffectez d'abord ces participants.");
                    return;
                }
                QSqlQuery deleteQuery(db);
                deleteQuery.prepare("DELETE FROM EQUIPE WHERE ID_EQUIPE = ?");
                deleteQuery.addBindValue(eq.idEquipe);
                if (!deleteQuery.exec()) {
                    QMessageBox::critical(this, "Erreur Oracle", "Suppression impossible :\n" + deleteQuery.lastError().text());
                    return;
                }
                if (!chargerEquipesDepuisOracle()) {
                    QMessageBox::warning(this, "Oracle", "La suppression est effectuée, mais le rechargement a échoué.");
                    return;
                }
                filtrerParComboBox();
                QMessageBox::information(this, "Succès", "L'équipe a été supprimée d'Oracle.");
            }
        });
    }
}

void GestionEquipes::ouvrirGestionChef(int idEquipe)
{
    QSqlDatabase db = QSqlDatabase::database();

    if (!db.isValid() || !db.isOpen()) {
        QMessageBox::critical(this, "Oracle",
                              "La connexion à la base de données est indisponible.");
        return;
    }

    // Vérifier et charger les participants de cette équipe
    QSqlQuery query(db);
    query.prepare(
        "SELECT ID_PARTICIPANT, NOM, PRENOM "
        "FROM PARTICIPANT "
        "WHERE ID_EQUIPE = ? "
        "ORDER BY NOM, PRENOM"
        );
    query.addBindValue(idEquipe);

    if (!query.exec()) {
        QMessageBox::critical(this, "Erreur Oracle",
                              query.lastError().text());
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle("Gestion du chef d'équipe");
    dialog.setFixedSize(420, 200);

    QVBoxLayout *layout = new QVBoxLayout(&dialog);

    QLabel *titre = new QLabel("Désigner le chef de cette équipe", &dialog);
    titre->setStyleSheet(
        "font-size: 15px; font-weight: bold; color: #1E3A8A;"
        );
    layout->addWidget(titre);

    QComboBox *comboChef = new QComboBox(&dialog);
    comboChef->addItem("Aucun chef", -1);

    int nombreParticipants = 0;

    while (query.next()) {
        int idParticipant = query.value(0).toInt();

        QString nomComplet =
            query.value(2).toString().trimmed() + " " +
            query.value(1).toString().trimmed();

        comboChef->addItem(nomComplet, idParticipant);
        nombreParticipants++;
    }

    if (nombreParticipants == 0) {
        QMessageBox::information(
            this, "Gestion du chef",
            "Cette équipe ne possède aucun participant.\n"
            "Inscrivez d'abord des membres."
            );
        return;
    }

    // Récupérer le chef actuellement désigné
    QSqlQuery chefActuel(db);
    chefActuel.prepare(
        "SELECT ID_CHEF FROM EQUIPE WHERE ID_EQUIPE = ?"
        );
    chefActuel.addBindValue(idEquipe);

    if (!chefActuel.exec() || !chefActuel.next()) {
        QMessageBox::critical(this, "Erreur Oracle",
                              chefActuel.lastError().text());
        return;
    }

    int idChefActuel = chefActuel.value(0).isNull()
                           ? -1
                           : chefActuel.value(0).toInt();

    int indexActuel = comboChef->findData(idChefActuel);
    comboChef->setCurrentIndex(indexActuel >= 0 ? indexActuel : 0);

    layout->addWidget(new QLabel("Chef d'équipe :", &dialog));
    layout->addWidget(comboChef);

    QHBoxLayout *buttons = new QHBoxLayout();

    QPushButton *btnEnregistrer =
        new QPushButton("Enregistrer", &dialog);
    QPushButton *btnAnnuler =
        new QPushButton("Annuler", &dialog);

    btnEnregistrer->setStyleSheet(
        "background-color: #2563EB; color: white;"
        "font-weight: bold; padding: 7px;"
        );

    buttons->addStretch();
    buttons->addWidget(btnEnregistrer);
    buttons->addWidget(btnAnnuler);

    layout->addLayout(buttons);

    connect(btnEnregistrer, &QPushButton::clicked,
            &dialog, &QDialog::accept);

    connect(btnAnnuler, &QPushButton::clicked,
            &dialog, &QDialog::reject);

    if (dialog.exec() != QDialog::Accepted)
        return;

    int nouvelIdChef = comboChef->currentData().toInt();

    QSqlQuery updateQuery(db);

    if (nouvelIdChef <= 0) {
        updateQuery.prepare(
            "UPDATE EQUIPE SET ID_CHEF = NULL "
            "WHERE ID_EQUIPE = ?"
            );
        updateQuery.addBindValue(idEquipe);
    } else {
        updateQuery.prepare(
            "UPDATE EQUIPE SET ID_CHEF = ? "
            "WHERE ID_EQUIPE = ?"
            );
        updateQuery.addBindValue(nouvelIdChef);
        updateQuery.addBindValue(idEquipe);
    }

    if (!updateQuery.exec()) {
        QMessageBox::critical(
            this, "Erreur Oracle",
            "Impossible de modifier le chef :\n" +
                updateQuery.lastError().text()
            );
        return;
    }

    if (!chargerEquipesDepuisOracle()) {
        QMessageBox::warning(
            this, "Oracle",
            "Le chef est enregistré, mais le rechargement a échoué."
            );
        return;
    }

    if (!ui->lineEdit->text().trimmed().isEmpty())
        filtrerEquipes(ui->lineEdit->text());
    else
        filtrerParComboBox();

    QMessageBox::information(
        this, "Succès",
        "Le chef d'équipe a été mis à jour."
        );
}


void GestionEquipes::ouvrirGestionMembres(int idEquipe, int maxMembres,
                                      QPushButton *labelNombre,
                                      QTextEdit *listeMembres)
{
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isValid() || !db.isOpen()) {
        QMessageBox::critical(this, "Oracle", "La connexion à la base de données est indisponible.");
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle("Gestion des membres de l'équipe");
    dialog.resize(760, 430);
    QVBoxLayout *layout = new QVBoxLayout(&dialog);

    QLabel *titre = new QLabel(QString("Membres de l'équipe (ID : %1)").arg(idEquipe), &dialog);
    titre->setStyleSheet("font-size: 16px; font-weight: bold; color: #1E3A8A;");
    layout->addWidget(titre);

    QTableWidget *table = new QTableWidget(&dialog);
    table->setColumnCount(5);
    table->setHorizontalHeaderLabels({"ID", "Nom", "Prénom", "Email", "Téléphone"});
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->setColumnHidden(0, true);
    layout->addWidget(table);

    QLabel *info = new QLabel(&dialog);
    layout->addWidget(info);

    QHBoxLayout *buttons = new QHBoxLayout();
    QPushButton *btnAjouter = new QPushButton("Ajouter un membre", &dialog);
    QPushButton *btnModifier = new QPushButton("Modifier le membre", &dialog);
    QPushButton *btnSupprimer = new QPushButton("Supprimer le membre", &dialog);
    QPushButton *btnFermer = new QPushButton("Fermer", &dialog);
    btnAjouter->setStyleSheet("background:#2563EB;color:white;padding:7px;font-weight:bold;");
    buttons->addWidget(btnAjouter);
    buttons->addWidget(btnModifier);
    buttons->addWidget(btnSupprimer);
    buttons->addStretch();
    buttons->addWidget(btnFermer);
    layout->addLayout(buttons);

    auto chargerTable = [&]() -> int {
        table->setRowCount(0);
        QSqlQuery q(db);
        q.prepare("SELECT ID_PARTICIPANT, NOM, PRENOM, EMAIL, TELEPHONE "
                  "FROM PARTICIPANT WHERE ID_EQUIPE = ? ORDER BY NOM, PRENOM");
        q.addBindValue(idEquipe);
        if (!q.exec()) {
            QMessageBox::critical(&dialog, "Erreur Oracle", q.lastError().text());
            return -1;
        }
        while (q.next()) {
            int row = table->rowCount();
            table->insertRow(row);
            for (int col = 0; col < 5; ++col)
                table->setItem(row, col, new QTableWidgetItem(q.value(col).toString()));
        }
        int count = table->rowCount();
        info->setText(QString("Nombre de membres : %1 / %2").arg(count).arg(maxMembres));
        return count;
    };

    auto editerParticipant = [&](bool modification) -> bool {
        int selectedRow = table->currentRow();
        if (modification && selectedRow < 0) {
            QMessageBox::information(&dialog, "Sélection", "Sélectionnez d'abord un membre.");
            return false;
        }
        int idParticipant = modification ? table->item(selectedRow, 0)->text().toInt() : 0;
        QDialog form(&dialog);
        form.setWindowTitle(modification ? "Modifier un membre" : "Ajouter un membre");
        QFormLayout formLayout(&form);
        QLineEdit nom(&form), prenom(&form), email(&form), telephone(&form);
        if (modification) {
            nom.setText(table->item(selectedRow, 1)->text());
            prenom.setText(table->item(selectedRow, 2)->text());
            email.setText(table->item(selectedRow, 3)->text());
            telephone.setText(table->item(selectedRow, 4)->text());
        }
        nom.setPlaceholderText("Nom (lettres uniquement)");
        prenom.setPlaceholderText("Prénom (lettres uniquement)");
        email.setPlaceholderText("exemple@gmail.com ou nom@esprit.tn");
        telephone.setPlaceholderText("8 chiffres - téléphone tunisien");
        formLayout.addRow("Nom :", &nom);
        formLayout.addRow("Prénom :", &prenom);
        formLayout.addRow("Email :", &email);
        formLayout.addRow("Téléphone :", &telephone);
        QDialogButtonBox box(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &form);
        formLayout.addRow(&box);
        QObject::connect(&box, &QDialogButtonBox::accepted, &form, &QDialog::accept);
        QObject::connect(&box, &QDialogButtonBox::rejected, &form, &QDialog::reject);
        if (form.exec() != QDialog::Accepted)
            return false;
        if (!nomValide(nom.text()) || !nomValide(prenom.text())) {
            QMessageBox::warning(&form, "Données invalides", "Le nom et le prénom doivent contenir uniquement des lettres (et espaces ou traits d'union).");
            return false;
        }
        if (!emailValide(email.text())) {
            QMessageBox::warning(&form, "Email invalide", "Saisissez une adresse email valide (ex. nom@gmail.com ou nom@esprit.tn). Les chiffres seuls ne sont pas acceptés.");
            return false;
        }
        if (!telephoneTunisienValide(telephone.text())) {
            QMessageBox::warning(&form, "Téléphone invalide", "Le numéro tunisien doit contenir exactement 8 chiffres et commencer par un préfixe valide.");
            return false;
        }

        QSqlQuery q(db);
        if (modification) {
            q.prepare("UPDATE PARTICIPANT SET NOM = ?, PRENOM = ?, EMAIL = ?, TELEPHONE = ? "
                      "WHERE ID_PARTICIPANT = ? AND ID_EQUIPE = ?");
            q.addBindValue(nom.text().trimmed());
            q.addBindValue(prenom.text().trimmed());
            q.addBindValue(email.text().trimmed());
            q.addBindValue(telephone.text().trimmed());
            q.addBindValue(idParticipant);
            q.addBindValue(idEquipe);
        } else {
            q.prepare("INSERT INTO PARTICIPANT "
                      "(ID_PARTICIPANT, NOM, PRENOM, EMAIL, TELEPHONE, ID_EQUIPE, DATE_PARTICIPANT) "
                      "SELECT NVL(MAX(ID_PARTICIPANT), 0) + 1, ?, ?, ?, ?, ?, SYSDATE FROM PARTICIPANT");
            q.addBindValue(nom.text().trimmed());
            q.addBindValue(prenom.text().trimmed());
            q.addBindValue(email.text().trimmed());
            q.addBindValue(telephone.text().trimmed());
            q.addBindValue(idEquipe);
        }
        if (!q.exec()) {
            QMessageBox::critical(&form, "Erreur Oracle", q.lastError().text());
            return false;
        }
        if (!modification) {
            PorteAccueil::assurerTables();
            PorteAccueil::genererCodesManquants();   // le nouveau participant reçoit son code
        }
        return true;
    };

    connect(btnAjouter, &QPushButton::clicked, &dialog, [&]() {
        int count = table->rowCount();
        if (maxMembres > 0 && count >= maxMembres) {
            QMessageBox::warning(&dialog, "Capacité atteinte", "Cette équipe a atteint le nombre maximal de membres.");
            return;
        }
        if (editerParticipant(false)) chargerTable();
    });
    connect(btnModifier, &QPushButton::clicked, &dialog, [&]() {
        if (editerParticipant(true)) chargerTable();
    });
    connect(btnSupprimer, &QPushButton::clicked, &dialog, [&]() {
        int row = table->currentRow();
        if (row < 0) {
            QMessageBox::information(&dialog, "Sélection", "Sélectionnez d'abord un membre.");
            return;
        }
        int idParticipant = table->item(row, 0)->text().toInt();
        if (QMessageBox::question(&dialog, "Confirmation", "Supprimer ce membre de l'équipe ?",
                                  QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
            return;
        QSqlQuery q(db);
        q.prepare("UPDATE EQUIPE SET ID_CHEF = NULL WHERE ID_EQUIPE = ? AND ID_CHEF = ?");
        q.addBindValue(idEquipe);
        q.addBindValue(idParticipant);
        if (!q.exec()) {
            QMessageBox::critical(&dialog, "Erreur Oracle", q.lastError().text());
            return;
        }
        q.prepare("DELETE FROM PARTICIPANT WHERE ID_PARTICIPANT = ? AND ID_EQUIPE = ?");
        q.addBindValue(idParticipant);
        q.addBindValue(idEquipe);
        if (!q.exec()) {
            QMessageBox::critical(&dialog, "Erreur Oracle", q.lastError().text());
            return;
        }
        chargerTable();
    });
    connect(btnFermer, &QPushButton::clicked, &dialog, &QDialog::accept);

    chargerTable();
    dialog.exec();

    if (chargerEquipesDepuisOracle()) {
        for (const Equipe &e : toutesLesEquipes) {
            if (e.idEquipe == idEquipe) {
                if (labelNombre)
                    labelNombre->setText(QString("%1 / %2").arg(e.nomsMembres.size()).arg(e.maxMembres));
                if (listeMembres)
                    listeMembres->setPlainText(e.nomsMembres.isEmpty()
                                                   ? "Aucun membre inscrit."
                                                   : e.nomsMembres.join("\n"));
                break;
            }
        }
        filtrerParComboBox();
    }
}
void GestionEquipes::genererRapportPDF()
{
    // Badges des membres : un badge par participant, avec la compétition à laquelle il participe.
    if (!chargerEquipesDepuisOracle()) {
        QMessageBox::warning(this, "Badges PDF",
                             "Impossible de lire les équipes depuis Oracle.\n"
                             "Vérifiez la connexion puis réessayez.");
        return;
    }

    struct Badge { QString nom, equipe, competition, lieu, date, code; bool chef = false; int idCompetition = 0; };
    QMap<int, LieuCompetition> lieuParId;
    for (const LieuCompetition &l : chargerLieuxCompetitions()) lieuParId.insert(l.id, l);

    // code d'accès de chaque participant (clé : "Prénom Nom|Équipe")
    PorteAccueil::genererCodesManquants();
    QMap<QString, QString> codeParMembre;
    for (const QStringList &ligne : PorteAccueil::listerCodes())
        codeParMembre.insert(ligne[0] + "|" + ligne[1], ligne[2]);

    QList<Badge> badges;
    for (const Equipe &e : toutesLesEquipes) {
        const auto it = lieuParId.constFind(e.idCompetition);
        QString lieu;
        QString date;
        if (it != lieuParId.constEnd()) {
            QStringList parts;
            if (!it->adresse.isEmpty()) parts << it->adresse;
            if (!it->ville.isEmpty() && !it->adresse.contains(it->ville, Qt::CaseInsensitive)) parts << it->ville;
            lieu = parts.join(", ");
            date = it->date;
        }
        for (const QString &membre : e.nomsMembres) {
            Badge b;
            b.nom = membre;
            b.equipe = e.nom;
            b.competition = e.competition;
            b.idCompetition = e.idCompetition;
            b.lieu = lieu;
            b.date = date;
            b.code = codeParMembre.value(membre + "|" + e.nom);
            b.chef = (!e.chef.isEmpty() && e.chef != "-" && membre.compare(e.chef, Qt::CaseInsensitive) == 0);
            badges.append(b);
        }
    }
    if (badges.isEmpty()) {
        QMessageBox::information(this, "Badges PDF", "Aucun participant inscrit : aucun badge à générer.");
        return;
    }
    // Regroupés par compétition, puis par équipe, le chef en premier.
    std::stable_sort(badges.begin(), badges.end(), [](const Badge &x, const Badge &y) {
        if (x.competition != y.competition) return x.competition < y.competition;
        if (x.equipe != y.equipe) return x.equipe < y.equipe;
        if (x.chef != y.chef) return x.chef;
        return x.nom < y.nom;
    });

    const QString defaultName = QString("Badges_HackTime_%1.pdf").arg(QDate::currentDate().toString("yyyyMMdd"));
    const QString fileName = QFileDialog::getSaveFileName(
        this, "Enregistrer les badges", defaultName, "Fichiers PDF (*.pdf)");
    if (fileName.isEmpty()) return;
    QString outputPath = fileName;
    if (!outputPath.endsWith(".pdf", Qt::CaseInsensitive)) outputPath += ".pdf";

    QPdfWriter pdf(outputPath);
    pdf.setPageSize(QPageSize(QPageSize::A4));
    pdf.setResolution(96);
    pdf.setTitle("HackTime - Badges des membres");
    pdf.setCreator("HackTime - Gestion des équipes");
    pdf.setPageMargins(QMarginsF(12, 12, 12, 12));

    QPainter painter(&pdf);
    if (!painter.isActive()) {
        QMessageBox::critical(this, "Badges PDF", "Impossible de créer le fichier PDF.");
        return;
    }
    painter.setRenderHint(QPainter::Antialiasing);

    const QRect pageRect = pdf.pageLayout().paintRectPixels(pdf.resolution());
    const int cols = 2, rows = 4, gap = 14;
    const int badgeW = (pageRect.width() - gap * (cols - 1)) / cols;
    const int badgeH = (pageRect.height() - gap * (rows - 1)) / rows;
    const QList<QColor> palette = {QColor("#2563EB"), QColor("#7C3AED"), QColor("#059669"), QColor("#DC2626"),
                                   QColor("#D97706"), QColor("#0891B2"), QColor("#DB2777"), QColor("#4F46E5")};

    auto dessinerBadge = [&](const QRect &r, const Badge &b) {
        const QColor couleur = palette[qAbs(b.idCompetition) % palette.size()];
        QPainterPath cadre;
        cadre.addRoundedRect(QRectF(r), 14, 14);
        painter.setPen(QPen(QColor("#CBD5E1"), 1.2, Qt::DashLine));   // repère de découpe
        painter.setBrush(Qt::white);
        painter.drawPath(cadre);

        // Bandeau supérieur : compétition.
        painter.save();
        painter.setClipPath(cadre);
        const int bandeH = int(r.height() * 0.34);
        painter.fillRect(QRect(r.left(), r.top(), r.width(), bandeH), couleur);
        painter.restore();

        // Trou de lanière.
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(255, 255, 255, 230));
        painter.drawRoundedRect(QRectF(r.center().x() - 24, r.top() + 8, 48, 8), 4, 4);

        painter.setPen(QColor(255, 255, 255, 215));
        painter.setFont(QFont("Segoe UI", 7, QFont::Bold));
        painter.drawText(QRect(r.left() + 14, r.top() + 22, r.width() - 28, 14), Qt::AlignLeft | Qt::AlignVCenter,
                         "HACKTIME  •  COMPÉTITION");
        painter.setPen(Qt::white);
        QFont fComp("Segoe UI", 13, QFont::Bold);
        painter.setFont(fComp);
        painter.drawText(QRect(r.left() + 14, r.top() + 38, r.width() - 28, bandeH - 42),
                         Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap,
                         QFontMetrics(fComp).elidedText(b.competition, Qt::ElideRight, (r.width() - 28) * 2));

        // Nom du membre.
        int y = r.top() + bandeH + 14;
        painter.setPen(QColor("#0F172A"));
        QFont fNom("Segoe UI", 15, QFont::Bold);
        painter.setFont(fNom);
        painter.drawText(QRect(r.left() + 14, y, r.width() - 28, 30), Qt::AlignLeft | Qt::AlignVCenter,
                         QFontMetrics(fNom).elidedText(b.nom, Qt::ElideRight, r.width() - 28));
        y += 32;

        // Rôle (pastille).
        const QString role = b.chef ? "CHEF D'ÉQUIPE" : "PARTICIPANT";
        QFont fRole("Segoe UI", 7, QFont::Bold);
        painter.setFont(fRole);
        const int rw = QFontMetrics(fRole).horizontalAdvance(role) + 18;
        painter.setPen(Qt::NoPen);
        painter.setBrush(b.chef ? QColor("#FEF3C7") : QColor("#E0E7FF"));
        painter.drawRoundedRect(QRect(r.left() + 14, y, rw, 18), 9, 9);
        painter.setPen(b.chef ? QColor("#92400E") : QColor("#3730A3"));
        painter.drawText(QRect(r.left() + 14, y, rw, 18), Qt::AlignCenter, role);
        y += 26;

        // Équipe, lieu d'accueil, date.
        painter.setPen(QColor("#334155"));
        QFont fInfo("Segoe UI", 8);
        painter.setFont(fInfo);
        const QFontMetrics fm(fInfo);
        const int largeur = r.width() - 28;
        painter.drawText(QRect(r.left() + 14, y, largeur, 15), Qt::AlignLeft | Qt::AlignVCenter,
                         fm.elidedText("Équipe : " + b.equipe, Qt::ElideRight, largeur));
        y += 16;
        painter.drawText(QRect(r.left() + 14, y, largeur, 15), Qt::AlignLeft | Qt::AlignVCenter,
                         fm.elidedText("Lieu : " + (b.lieu.isEmpty() ? QString("à confirmer") : b.lieu), Qt::ElideRight, largeur));
        y += 16;
        if (!b.date.isEmpty())
            painter.drawText(QRect(r.left() + 14, y, largeur, 15), Qt::AlignLeft | Qt::AlignVCenter, "Date : " + b.date);
        y += 18;
        if (!b.code.isEmpty()) {
            painter.setPen(QColor("#0F172A"));
            painter.setFont(QFont("Segoe UI", 10, QFont::Bold));
            painter.drawText(QRect(r.left() + 14, y, largeur, 18), Qt::AlignLeft | Qt::AlignVCenter,
                             "Code d'accès : " + b.code);
        }

        // Pied de badge.
        painter.fillRect(QRect(r.left(), r.bottom() - 8, r.width(), 9), couleur);
    };

    const int parPage = cols * rows;
    for (int i = 0; i < badges.size(); ++i) {
        if (i > 0 && i % parPage == 0) pdf.newPage();
        const int pos = i % parPage;
        const int c = pos % cols;
        const int rr = pos / cols;
        const QRect r(pageRect.left() + c * (badgeW + gap), pageRect.top() + rr * (badgeH + gap), badgeW, badgeH);
        dessinerBadge(r, badges[i]);
    }

    painter.end();
    QMessageBox::information(this, "Badges PDF",
                             QString("%1 badge(s) généré(s) :\n%2").arg(badges.size()).arg(outputPath));
}

bool GestionEquipes::chargerEquipesDepuisOracle()
{
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isValid() || !db.isOpen()) {
        qDebug() << "Connexion Oracle indisponible :" << db.lastError().text();
        return false;
    }

    QSqlQuery query(db);
    const QString sql =
        "SELECT e.ID_EQUIPE, e.NOM_EQUIPE, e.DATE_INSCRIPTION, "
        "e.ID_COMPETITION, c.NOM, c.NB_MAX_MEMBRES, e.ID_CHEF, e.VILLE "
        "FROM EQUIPE e LEFT JOIN COMPETITION c "
        "ON c.ID_COMPETITION = e.ID_COMPETITION "
        "ORDER BY e.ID_EQUIPE";
    if (!query.exec(sql)) {
        qDebug() << "Erreur lecture EQUIPE :" << query.lastError().text();
        return false;
    }

    QList<Equipe> equipesChargees;
    while (query.next()) {
        Equipe eq;
        eq.idEquipe = query.value(0).toInt();
        eq.nom = query.value(1).toString();
        eq.date = query.value(2).toDate().toString("dd/MM/yyyy");
        eq.idCompetition = query.value(3).toInt();
        eq.idChef = query.value(6).toInt();
        eq.ville = query.value(7).toString().trimmed();
        eq.competition = query.value(4).toString();
        if (eq.competition.isEmpty())
            eq.competition = QString::number(eq.idCompetition);

        eq.maxMembres = query.value(5).toInt();

        // Lire les vrais participants rattaches a cette equipe.
        QSqlQuery membresQuery(db);
        membresQuery.prepare(
            "SELECT NOM, PRENOM FROM PARTICIPANT "
            "WHERE ID_EQUIPE = ? ORDER BY NOM, PRENOM");
        membresQuery.addBindValue(eq.idEquipe);

        if (!membresQuery.exec()) {
            qDebug() << "Erreur lecture PARTICIPANT pour equipe"
                     << eq.idEquipe << ":" << membresQuery.lastError().text();
            return false;
        }

        while (membresQuery.next()) {
            const QString nom = membresQuery.value(0).toString().trimmed();
            const QString prenom = membresQuery.value(1).toString().trimmed();
            const QString nomComplet = (prenom + " " + nom).trimmed();
            if (!nomComplet.isEmpty())
                eq.nomsMembres.append(nomComplet);
        }

        const int nbMembres = eq.nomsMembres.size();

        // Le chef est un participant de la même équipe, référencé par ID_CHEF.
        eq.chef = "-";
        if (eq.idChef > 0) {
            QSqlQuery chefQuery(db);
            chefQuery.prepare(
                "SELECT NOM, PRENOM FROM PARTICIPANT "
                "WHERE ID_PARTICIPANT = ? AND ID_EQUIPE = ?");
            chefQuery.addBindValue(eq.idChef);
            chefQuery.addBindValue(eq.idEquipe);
            if (chefQuery.exec() && chefQuery.next()) {
                const QString nom = chefQuery.value(0).toString().trimmed();
                const QString prenom = chefQuery.value(1).toString().trimmed();
                eq.chef = (prenom + " " + nom).trimmed();
            }
        }

        eq.membres = QString::number(nbMembres) + "/" +
                     QString::number(eq.maxMembres);

        if (nbMembres == 0)
            eq.statut = "Incomplète";
        else if (eq.maxMembres > 0 && nbMembres >= eq.maxMembres)
            eq.statut = "Active";
        else
            eq.statut = "En cours";

        equipesChargees.append(eq);
    }

    toutesLesEquipes = equipesChargees;
    equipesAffichees = toutesLesEquipes;
    actualiserStatistiques();
    qDebug() << "Nombre d'equipes chargees :" << toutesLesEquipes.size();
    return true;
}
