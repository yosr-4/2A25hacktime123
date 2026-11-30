#include "rapportemploye.h"

#include <QDate>
#include <QDateTime>
#include <QFile>
#include <QPageLayout>
#include <QPageSize>
#include <QPrinter>
#include <QTextDocument>
#include <QtCore/private/qzipwriter_p.h>

RapportEmploye::RapportEmploye(const QList<Employe> &selection, const QList<Employe> &tous,
                               const QList<CompetitionGeree> &competitions, const QString &auteur,
                               const QString &filtres)
    : selection(selection), competitions(competitions), auteur(auteur), filtres(filtres)
{
    for (int i = 0; i < tous.size(); ++i)
        nomsEmployes[tous.at(i).getId()] = tous.at(i).nomComplet();
}

// ======================================================================
//  Données du rapport
// ======================================================================
RapportEmploye::Indicateurs RapportEmploye::indicateurs() const
{
    Indicateurs n;
    n.total = selection.size();
    for (int i = 0; i < selection.size(); ++i) {
        const QString role = selection.at(i).getRole();
        if (role == "ADMINISTRATEUR")
            ++n.administrateurs;
        else if (role == "JURY")
            ++n.jury;
        else
            ++n.organisateurs;
        if (Employe::enAlerte(selection.at(i), competitions))
            ++n.alertes;
    }
    for (int i = 0; i < competitions.size(); ++i) {
        if (!competitions.at(i).estActive())
            continue;
        ++n.competitionsActives;
        if (competitions.at(i).responsables.isEmpty())
            ++n.sansResponsable;
    }
    return n;
}

QList<QPair<QString, int> > RapportEmploye::repartitionRoles() const
{
    return Employe::statistiquesParRole(selection);
}

QString RapportEmploye::categorie(const Employe &e) const
{
    QString couleur;
    const QString etat = Employe::etat(e, competitions, &couleur);
    return couleur == "rouge" ? QString("En alerte") : etat;
}

QList<QPair<QString, int> > RapportEmploye::repartitionCharge() const
{
    const QStringList categories = QStringList() << "Libre" << "Normal" << "Complet" << "En alerte" << "Non concerné";
    QList<QPair<QString, int> > resultat;
    for (int c = 0; c < categories.size(); ++c) {
        int n = 0;
        for (int i = 0; i < selection.size(); ++i) {
            if (categorie(selection.at(i)) == categories.at(c))
                ++n;
        }
        resultat << qMakePair(categories.at(c), n);
    }
    return resultat;
}

QString RapportEmploye::nomsResponsables(const CompetitionGeree &c) const
{
    QStringList noms;
    for (int i = 0; i < c.responsables.size(); ++i)
        noms << nomsEmployes.value(c.responsables.at(i), Employe::codeDepuisId(c.responsables.at(i)));
    return noms.isEmpty() ? QString("Aucun responsable") : noms.join(", ");
}

QString RapportEmploye::competitionsActives(const Employe &e) const
{
    const QList<CompetitionGeree> actives = Employe::activesDe(e.getId(), competitions);
    QStringList textes;
    for (int i = 0; i < actives.size(); ++i)
        textes << actives.at(i).nom + " (" + actives.at(i).periode() + ")";
    return textes.join(" ; ");
}

// ======================================================================
//  PDF : rapport mis en page (QTextDocument -> QPrinter)
// ======================================================================
namespace {

const char *const BLEU = "#1a5ae8";
const char *const MARINE = "#111b2b";

QString esc(const QString &texte)
{
    return texte.toHtmlEscaped();
}

// couleurs (fond, texte) d'un rôle ou d'un état de charge
void couleurs(const QString &libelle, QString *fond, QString *texte)
{
    if (libelle == "Administrateur" || libelle == "Libre") {
        *fond = "#e2ebff"; *texte = "#1a5ae8";
    } else if (libelle == "Organisateur" || libelle == "Normal") {
        *fond = "#dcf5e5"; *texte = "#1c9552";
    } else if (libelle == "Jury" || libelle == "Complet") {
        *fond = "#fff0dc"; *texte = "#a85f00";
    } else if (libelle == "En alerte") {
        *fond = "#fde5e5"; *texte = "#d33a3a";
    } else {
        *fond = "#eef1f6"; *texte = "#5d6880";
    }
}

QString pastille(const QString &libelle)
{
    QString fond, texte;
    couleurs(libelle, &fond, &texte);
    return QString("<span style=\"background-color:%1;color:%2;font-weight:bold;\">&nbsp;%3&nbsp;</span>")
        .arg(fond, texte, esc(libelle));
}

// une carte d'indicateur (valeur + libellé)
QString carte(const QString &valeur, const QString &libelle, const QString &couleur)
{
    return QString("<td width=\"16%\" bgcolor=\"#f5f8ff\" style=\"padding:10px;\">"
                   "<span style=\"font-size:20pt;font-weight:bold;color:%1;\">%2</span><br>"
                   "<span style=\"font-size:8pt;color:#5a6782;\">%3</span></td>")
        .arg(couleur, valeur, esc(libelle));
}

// en-tête de tableau ; largeurs : pourcentage de chaque colonne
QString enTeteTableau(const QStringList &colonnes, const QList<int> &largeurs)
{
    // <thead> : l'en-tête est répété en haut de chaque page quand le tableau continue
    QString html = "<thead><tr>";
    for (int i = 0; i < colonnes.size(); ++i)
        html += QString("<th nowrap align=\"left\" width=\"%1%\" bgcolor=\"%2\" style=\"color:#ffffff;font-size:8.5pt;padding:6px;\">%3</th>")
                    .arg(i < largeurs.size() ? largeurs.at(i) : 10).arg(MARINE, esc(colonnes.at(i)));
    return html + "</tr></thead>";
}

} // namespace

// Fiche PDF d'un seul employé : uniquement ses données (rien sur les autres employés)
bool RapportEmploye::exporterFichePdf(const Employe &e, const QString &chemin)
{
    const QString maintenant = QDateTime::currentDateTime().toString("dd/MM/yyyy à HH:mm");
    const QList<CompetitionGeree> gerees = [&]() {
        QList<CompetitionGeree> liste;
        for (int i = 0; i < competitions.size(); ++i) {
            if (competitions.at(i).responsables.contains(e.getId()))
                liste << competitions.at(i);
        }
        return liste;
    }();
    const QList<CompetitionGeree> jury = CompetitionGeree::jugeesPar(e.getId());
    const QMap<int, int> equipes = CompetitionGeree::nombreEquipes();
    const QMap<int, int> ateliers = CompetitionGeree::nombreAteliers();
    const QList<Notification> historique = Notification::historiqueDe(e.getLogin(), e.nomComplet(), 12);
    const int actives = Employe::charge(e.getId(), competitions);
    const QString etat = categorie(e);
    QString acces = Employe::acces(e.getId());
    const QMap<QString, QString> libellesAcces = {
        {"TOUT", "Toute l'application"}, {"COMPETITIONS", "Gestion des compétitions"},
        {"EQUIPES", "Gestion des équipes"}, {"PARTICIPANTS", "Gestion des participants"},
        {"ATELIERS", "Gestion des ateliers"}, {"EMPLOYES", "Gestion des employés"}};
    acces = libellesAcces.value(acces, acces.isEmpty() ? QString("Selon le rôle") : acces);
    int totalEquipes = 0, totalAteliers = 0;
    for (int i = 0; i < gerees.size(); ++i) {
        totalEquipes += equipes.value(gerees.at(i).id);
        totalAteliers += ateliers.value(gerees.at(i).id);
    }

    QString html;
    // ---- en-tête
    html += QString("<table width=\"100%\" cellspacing=\"0\" cellpadding=\"14\"><tr>"
                    "<td bgcolor=\"%1\"><span style=\"font-size:22pt;font-weight:bold;color:#ffffff;\">Hack</span>"
                    "<span style=\"font-size:22pt;font-weight:bold;color:#f07c1b;\">Time</span><br>"
                    "<span style=\"font-size:8pt;color:#aeb8c9;\">GESTION INTELLIGENTE DE HACKATHONS</span></td>"
                    "<td bgcolor=\"%1\" align=\"right\"><span style=\"font-size:15pt;font-weight:bold;color:#ffffff;\">"
                    "Fiche employé</span><br>"
                    "<span style=\"font-size:8.5pt;color:#c4ccda;\">Éditée le %2 par %3</span></td>"
                    "</tr></table>"
                    "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\"><tr>"
                    "<td bgcolor=\"%4\" height=\"4\" style=\"font-size:1pt;\"></td></tr></table>")
                .arg(MARINE, maintenant, esc(auteur), BLEU);

    // ---- identité
    html += QString("<table width=\"100%\" cellspacing=\"0\" cellpadding=\"12\" style=\"margin-top:10px;\"><tr>"
                    "<td width=\"13%\" nowrap bgcolor=\"#e2ebff\" align=\"center\" valign=\"middle\">"
                    "<span style=\"font-size:24pt;font-weight:bold;color:%1;\">%2</span></td>"
                    "<td bgcolor=\"#f5f8ff\" valign=\"middle\">"
                    "<span style=\"font-size:18pt;font-weight:bold;color:#0f1a38;\">%3</span>&nbsp;&nbsp;%4&nbsp;%5<br>"
                    "<span style=\"font-size:9.5pt;color:#5a6782;\">%6</span></td></tr></table>")
                .arg(BLEU, esc(e.initiales()), esc(e.nomComplet()), pastille(e.libelleRole()), pastille(etat),
                     esc(e.getEmail()));

    html += "<p style=\"font-size:13pt;font-weight:bold;color:#111b2b;\">1. Informations du compte</p>"
            "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"7\">";
    const QList<QPair<QString, QString> > infos = {
        {"Nom", e.getNom()}, {"Prénom", e.getPrenom()}, {"Adresse e-mail", e.getEmail()},
        {"Login (connexion)", e.getLogin()}, {"Rôle", e.libelleRole()}, {"Accès dans l'application", acces},
        {"Peut gérer des compétitions", e.peutGerer() ? QString("Oui") : QString("Non (membre du jury)")}};
    for (int i = 0; i < infos.size(); ++i) {
        const QString fond = (i % 2 == 0) ? "#f6f8fc" : "#ffffff";
        html += QString("<tr><td width=\"30%\" bgcolor=\"%1\" style=\"font-size:9pt;color:#5a6782;\">%2</td>"
                        "<td bgcolor=\"%1\" style=\"font-size:9.5pt;font-weight:bold;color:#0f1a38;\">%3</td></tr>")
                    .arg(fond, esc(infos.at(i).first), esc(infos.at(i).second));
    }
    html += "</table>";

    // ---- indicateurs personnels
    html += "<p style=\"font-size:13pt;font-weight:bold;color:#111b2b;\">2. Indicateurs</p>"
            "<table width=\"100%\" cellspacing=\"6\" cellpadding=\"0\"><tr>";
    html += carte(QString::number(gerees.size()), "Compétitions gérées", BLEU);
    html += carte(QString::number(actives), "Compétitions actives", "#7a4be0");
    html += carte(QString("%1 / %2").arg(actives).arg(Employe::MAX_ACTIVES), "Charge de gestion",
                  etat == "En alerte" ? "#d33a3a" : (etat == "Complet" ? "#a85f00" : "#1c9552"));
    html += carte(QString::number(jury.size()), "Compétitions jugées", "#a85f00");
    html += carte(QString::number(totalEquipes), "Équipes dans ses compétitions", "#1c9552");
    html += carte(QString::number(totalAteliers), "Ateliers dans ses compétitions", "#0fa3b1");
    html += "</tr></table>";

    // jauge de charge
    const int pourcent = qMin(100, actives * 100 / Employe::MAX_ACTIVES);
    const QString couleurJauge = etat == "En alerte" ? "#d33a3a" : (etat == "Complet" ? "#ff8c1a" : "#1c9552");
    html += QString("<p style=\"font-size:9.5pt;color:#0f1a38;\"><b>Charge actuelle : %1</b> — %2 compétition(s) "
                    "active(s) sur %3 autorisée(s).</p>"
                    "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\"><tr>"
                    "<td width=\"%4%\" bgcolor=\"%5\" style=\"font-size:9pt;\">&nbsp;</td>"
                    "<td width=\"%6%\" bgcolor=\"#eef2f9\" style=\"font-size:9pt;\">&nbsp;</td></tr></table>")
                .arg(esc(etat)).arg(actives).arg(Employe::MAX_ACTIVES)
                .arg(qMax(1, pourcent)).arg(couleurJauge).arg(100 - qMax(1, pourcent));

    const QList<Alerte> alertes = Employe::alertes(QList<Employe>() << e, competitions);
    if (alertes.isEmpty()) {
        html += "<table width=\"100%\" cellpadding=\"8\" style=\"margin-top:8px;\"><tr><td bgcolor=\"#dcf5e5\" "
                "style=\"color:#1c9552;\">✔ Aucune alerte de charge pour cet employé.</td></tr></table>";
    } else {
        html += "<table width=\"100%\" cellpadding=\"8\" style=\"margin-top:8px;\"><tr><td bgcolor=\"#fde5e5\" "
                "style=\"color:#b02a2a;\">";
        for (int i = 0; i < alertes.size(); ++i)
            html += "⚠ " + esc(alertes.at(i).message) + "<br>";
        html += "</td></tr></table>";
    }

    // ---- compétitions gérées
    html += "<p style=\"font-size:13pt;font-weight:bold;color:#111b2b;\">3. Compétitions gérées (table GERER)</p>";
    if (gerees.isEmpty()) {
        html += "<p style=\"font-size:9.5pt;color:#8a94a8;\">Aucune compétition gérée.</p>";
    } else {
        html += "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"6\">";
        html += enTeteTableau(QStringList() << "Compétition" << "Thème" << "Dates" << "Statut" << "Mode"
                                            << "Équipes" << "Ateliers" << "Co-resp.",
                              QList<int>() << 16 << 13 << 18 << 11 << 11 << 9 << 9 << 13);
        for (int i = 0; i < gerees.size(); ++i) {
            const CompetitionGeree &c = gerees.at(i);
            QStringList autres;
            for (int r = 0; r < c.responsables.size(); ++r) {
                if (c.responsables.at(r) != e.getId())
                    autres << nomsEmployes.value(c.responsables.at(r));
            }
            const QString fond = (i % 2 == 0) ? "#ffffff" : "#f6f8fc";
            const QString couleurStatut = c.statut == "EN_COURS" ? "#1c9552" : (c.statut == "PLANIFIEE" ? BLEU : "#5d6880");
            html += QString("<tr><td bgcolor=\"%1\" style=\"font-size:8.5pt;\"><b>%2</b></td>"
                            "<td bgcolor=\"%1\" style=\"font-size:8.5pt;\">%3</td>"
                            "<td bgcolor=\"%1\" style=\"font-size:8.5pt;\">%4</td>"
                            "<td nowrap bgcolor=\"%1\" style=\"font-size:8.5pt;color:%5;font-weight:bold;\">%6</td>"
                            "<td nowrap bgcolor=\"%1\" style=\"font-size:8.5pt;\">%7</td>"
                            "<td bgcolor=\"%1\" align=\"center\" style=\"font-size:8.5pt;\">%8</td>"
                            "<td bgcolor=\"%1\" align=\"center\" style=\"font-size:8.5pt;\">%9</td>"
                            "<td bgcolor=\"%1\" style=\"font-size:8.5pt;\">%10</td></tr>")
                        .arg(fond, esc(c.nom), esc(c.theme), esc(c.periode()), couleurStatut, esc(c.libelleStatut()),
                             esc(c.libelleMode()))
                        .arg(equipes.value(c.id)).arg(ateliers.value(c.id))
                        .arg(autres.isEmpty() ? QString("—") : esc(autres.join(", ")));
        }
        html += "</table>";
    }

    // ---- compétitions jugées (rôle Jury)
    html += "<p style=\"font-size:13pt;font-weight:bold;color:#111b2b;\">4. Compétitions jugées (jury)</p>";
    if (jury.isEmpty()) {
        html += QString("<p style=\"font-size:9.5pt;color:#8a94a8;\">%1</p>")
                    .arg(e.getRole() == "JURY" ? "Aucune compétition ne lui est encore confiée comme jury."
                                               : "Non concerné : cet employé n'est pas membre du jury.");
    } else {
        html += "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"6\">";
        html += enTeteTableau(QStringList() << "Compétition" << "Thème" << "Dates" << "Statut" << "Mode",
                              QList<int>() << 26 << 22 << 24 << 14 << 14);
        for (int i = 0; i < jury.size(); ++i) {
            const CompetitionGeree &c = jury.at(i);
            const QString fond = (i % 2 == 0) ? "#ffffff" : "#f6f8fc";
            html += QString("<tr><td bgcolor=\"%1\" style=\"font-size:8.5pt;\"><b>%2</b></td>"
                            "<td bgcolor=\"%1\" style=\"font-size:8.5pt;\">%3</td>"
                            "<td bgcolor=\"%1\" style=\"font-size:8.5pt;\">%4</td>"
                            "<td bgcolor=\"%1\" style=\"font-size:8.5pt;\">%5</td>"
                            "<td bgcolor=\"%1\" style=\"font-size:8.5pt;\">%6</td></tr>")
                        .arg(fond, esc(c.nom), esc(c.theme), esc(c.periode()), esc(c.libelleStatut()),
                             esc(c.libelleMode()));
        }
        html += "</table>";
    }

    // ---- historique
    html += "<p style=\"font-size:13pt;font-weight:bold;color:#111b2b;\">5. Historique récent</p>";
    if (historique.isEmpty()) {
        html += "<p style=\"font-size:9.5pt;color:#8a94a8;\">Aucune action enregistrée pour cet employé.</p>";
    } else {
        html += "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"6\">";
        html += enTeteTableau(QStringList() << "Date" << "Action" << "Détail" << "Par",
                              QList<int>() << 16 << 13 << 55 << 16);
        for (int i = 0; i < historique.size(); ++i) {
            const Notification &n = historique.at(i);
            const QString fond = (i % 2 == 0) ? "#ffffff" : "#f6f8fc";
            html += QString("<tr><td bgcolor=\"%1\" style=\"font-size:8.5pt;\">%2</td>"
                            "<td bgcolor=\"%1\" style=\"font-size:8.5pt;font-weight:bold;\">%3</td>"
                            "<td bgcolor=\"%1\" style=\"font-size:8.5pt;\">%4</td>"
                            "<td bgcolor=\"%1\" style=\"font-size:8.5pt;color:#5a6782;\">%5</td></tr>")
                        .arg(fond, n.getDate().toString("dd/MM/yyyy HH:mm"), esc(n.getAction().toLower().replace('_', ' ')),
                             esc(n.getMessage()), esc(n.getAuteur()));
        }
        html += "</table>";
    }

    html += QString("<p style=\"font-size:7.5pt;color:#8a94a8;\">Document confidentiel — il contient uniquement les "
                    "données de %1. Le mot de passe n'est jamais imprimé. Généré par HackTime (module Gestion des "
                    "employés).</p>").arg(esc(e.nomComplet()));

    QPrinter imprimante(QPrinter::HighResolution);
    imprimante.setOutputFormat(QPrinter::PdfFormat);
    imprimante.setOutputFileName(chemin);
    imprimante.setPageSize(QPageSize(QPageSize::A4));
    imprimante.setPageOrientation(QPageLayout::Portrait);
    // QTextDocument ajoute déjà sa propre marge (environ 2 cm) autour de chaque page
    imprimante.setPageMargins(QMarginsF(0, 0, 0, 0), QPageLayout::Millimeter);
    imprimante.setDocName("HackTime - Fiche de " + e.nomComplet());

    QTextDocument document;
    document.setDefaultFont(QFont("Segoe UI", 9));
    document.setHtml(html);
    document.print(&imprimante);   // numéro de page ajouté en bas de chaque page
    return QFile::exists(chemin);
}

// ======================================================================
//  Excel : classeur .xlsx (format Office Open XML, fichiers XML zippés)
// ======================================================================
namespace {

// styles (index dans cellXfs de styles.xml)
enum StyleCellule { Normal = 0, EnTete, Texte, Nombre, Titre, Gras, Date, Pourcent, Sous, TexteAlt, NombreAlt };

struct Cellule {
    QVariant valeur;
    int style;
};

QString colonne(int index)   // 0 -> A, 25 -> Z, 26 -> AA
{
    QString nom;
    ++index;
    while (index > 0) {
        const int reste = (index - 1) % 26;
        nom.prepend(QChar('A' + reste));
        index = (index - 1) / 26;
    }
    return nom;
}

QString xml(const QString &texte)
{
    QString t = texte.toHtmlEscaped();
    t.replace("\n", "&#10;");
    return t;
}

// une feuille : lignes de cellules, largeurs de colonnes, filtre automatique, volets figés
class Feuille
{
public:
    QString nom;
    QList<QList<Cellule> > lignes;
    QList<double> largeurs;
    int ligneFiltre = -1;      // ligne d'en-tête du filtre automatique (0 = première)
    int colonnesFiltre = 0;
    bool figerEnTete = false;

    void ajouter(const QList<Cellule> &ligne) { lignes << ligne; }
    void vide() { lignes << QList<Cellule>(); }

    QByteArray contenu() const
    {
        QString x = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                    "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
                    "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">";
        if (figerEnTete && ligneFiltre >= 0)
            x += QString("<sheetViews><sheetView workbookViewId=\"0\"><pane ySplit=\"%1\" topLeftCell=\"A%2\" "
                         "activePane=\"bottomLeft\" state=\"frozen\"/></sheetView></sheetViews>")
                     .arg(ligneFiltre + 1).arg(ligneFiltre + 2);
        if (!largeurs.isEmpty()) {
            x += "<cols>";
            for (int i = 0; i < largeurs.size(); ++i)
                x += QString("<col min=\"%1\" max=\"%1\" width=\"%2\" customWidth=\"1\"/>").arg(i + 1).arg(largeurs.at(i));
            x += "</cols>";
        }
        x += "<sheetData>";
        for (int r = 0; r < lignes.size(); ++r) {
            x += QString("<row r=\"%1\">").arg(r + 1);
            const QList<Cellule> &ligne = lignes.at(r);
            for (int c = 0; c < ligne.size(); ++c) {
                const QString ref = colonne(c) + QString::number(r + 1);
                const QVariant &v = ligne.at(c).valeur;
                const int s = ligne.at(c).style;
                if (!v.isValid() || (v.typeId() == QMetaType::QString && v.toString().isEmpty())) {
                    x += QString("<c r=\"%1\" s=\"%2\"/>").arg(ref).arg(s);
                } else if (v.typeId() == QMetaType::QDate) {
                    const qint64 jours = QDate(1899, 12, 30).daysTo(v.toDate());   // date Excel
                    x += QString("<c r=\"%1\" s=\"%2\"><v>%3</v></c>").arg(ref).arg(s).arg(jours);
                } else if (v.typeId() == QMetaType::Int || v.typeId() == QMetaType::Double) {
                    x += QString("<c r=\"%1\" s=\"%2\"><v>%3</v></c>").arg(ref).arg(s).arg(v.toDouble());
                } else {
                    x += QString("<c r=\"%1\" s=\"%2\" t=\"inlineStr\"><is><t xml:space=\"preserve\">%3</t></is></c>")
                             .arg(ref).arg(s).arg(xml(v.toString()));
                }
            }
            x += "</row>";
        }
        x += "</sheetData>";
        if (ligneFiltre >= 0 && colonnesFiltre > 0 && lignes.size() > ligneFiltre + 1)
            x += QString("<autoFilter ref=\"A%1:%2%3\"/>")
                     .arg(ligneFiltre + 1).arg(colonne(colonnesFiltre - 1)).arg(lignes.size());
        x += "<pageMargins left=\"0.5\" right=\"0.5\" top=\"0.6\" bottom=\"0.6\" header=\"0.3\" footer=\"0.3\"/>"
             "<pageSetup orientation=\"landscape\" paperSize=\"9\"/></worksheet>";
        return x.toUtf8();
    }
};

Cellule txt(const QString &t, int style = Texte) { return Cellule{t, style}; }
Cellule nb(double n, int style = Nombre) { return Cellule{n, style}; }

QByteArray styles()
{
    // polices : 0 normale, 1 en-tête blanche, 2 titre, 3 gras, 4 discrète
    // remplissages : 0 aucun, 1 gris125 (obligatoire), 2 marine, 3 bleu très clair
    // bordures : 0 aucune, 1 fine grise
    return QByteArray(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
        "<numFmts count=\"1\"><numFmt numFmtId=\"164\" formatCode=\"dd/mm/yyyy\"/></numFmts>"
        "<fonts count=\"5\">"
        "<font><sz val=\"11\"/><color rgb=\"FF0F1A38\"/><name val=\"Calibri\"/></font>"
        "<font><b/><sz val=\"11\"/><color rgb=\"FFFFFFFF\"/><name val=\"Calibri\"/></font>"
        "<font><b/><sz val=\"16\"/><color rgb=\"FF111B2B\"/><name val=\"Calibri\"/></font>"
        "<font><b/><sz val=\"11\"/><color rgb=\"FF111B2B\"/><name val=\"Calibri\"/></font>"
        "<font><i/><sz val=\"10\"/><color rgb=\"FF5A6782\"/><name val=\"Calibri\"/></font>"
        "</fonts>"
        "<fills count=\"4\">"
        "<fill><patternFill patternType=\"none\"/></fill>"
        "<fill><patternFill patternType=\"gray125\"/></fill>"
        "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FF111B2B\"/><bgColor indexed=\"64\"/></patternFill></fill>"
        "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FFF3F6FC\"/><bgColor indexed=\"64\"/></patternFill></fill>"
        "</fills>"
        "<borders count=\"2\">"
        "<border><left/><right/><top/><bottom/><diagonal/></border>"
        "<border><left style=\"thin\"><color rgb=\"FFD5DCEA\"/></left><right style=\"thin\"><color rgb=\"FFD5DCEA\"/></right>"
        "<top style=\"thin\"><color rgb=\"FFD5DCEA\"/></top><bottom style=\"thin\"><color rgb=\"FFD5DCEA\"/></bottom><diagonal/></border>"
        "</borders>"
        "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>"
        "<cellXfs count=\"11\">"
        "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/>"
        "<xf numFmtId=\"0\" fontId=\"1\" fillId=\"2\" borderId=\"1\" xfId=\"0\" applyFont=\"1\" applyFill=\"1\" applyBorder=\"1\" applyAlignment=\"1\"><alignment vertical=\"center\" wrapText=\"1\"/></xf>"
        "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"1\" xfId=\"0\" applyBorder=\"1\" applyAlignment=\"1\"><alignment vertical=\"top\" wrapText=\"1\"/></xf>"
        "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"1\" xfId=\"0\" applyBorder=\"1\" applyAlignment=\"1\"><alignment horizontal=\"center\" vertical=\"top\"/></xf>"
        "<xf numFmtId=\"0\" fontId=\"2\" fillId=\"0\" borderId=\"0\" xfId=\"0\" applyFont=\"1\"/>"
        "<xf numFmtId=\"0\" fontId=\"3\" fillId=\"0\" borderId=\"0\" xfId=\"0\" applyFont=\"1\"/>"
        "<xf numFmtId=\"164\" fontId=\"0\" fillId=\"0\" borderId=\"1\" xfId=\"0\" applyNumberFormat=\"1\" applyBorder=\"1\" applyAlignment=\"1\"><alignment horizontal=\"center\" vertical=\"top\"/></xf>"
        "<xf numFmtId=\"9\" fontId=\"0\" fillId=\"0\" borderId=\"1\" xfId=\"0\" applyNumberFormat=\"1\" applyBorder=\"1\" applyAlignment=\"1\"><alignment horizontal=\"center\"/></xf>"
        "<xf numFmtId=\"0\" fontId=\"4\" fillId=\"0\" borderId=\"0\" xfId=\"0\" applyFont=\"1\"/>"
        "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"3\" borderId=\"1\" xfId=\"0\" applyFill=\"1\" applyBorder=\"1\" applyAlignment=\"1\"><alignment vertical=\"top\" wrapText=\"1\"/></xf>"
        "<xf numFmtId=\"0\" fontId=\"3\" fillId=\"3\" borderId=\"1\" xfId=\"0\" applyFont=\"1\" applyFill=\"1\" applyBorder=\"1\" applyAlignment=\"1\"><alignment horizontal=\"center\"/></xf>"
        "</cellXfs>"
        "<cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles>"
        "</styleSheet>");
}

} // namespace

bool RapportEmploye::exporterExcel(const QString &chemin, QString *erreur)
{
    const Indicateurs n = indicateurs();
    const QString maintenant = QDateTime::currentDateTime().toString("dd/MM/yyyy à HH:mm");

    // ---------------------------------------------------------------- Feuille 1 : Employés
    Feuille employes;
    employes.nom = "Employés";
    employes.largeurs << 18 << 16 << 32 << 18 << 16 << 12 << 12 << 16 << 60;
    employes.ajouter({txt("HackTime — Liste des employés", Titre)});
    employes.ajouter({txt(QString("Généré le %1 par %2 · Filtres : %3").arg(maintenant, auteur, filtres), Sous)});
    employes.vide();
    employes.ligneFiltre = 3;
    employes.colonnesFiltre = 9;
    employes.figerEnTete = true;
    employes.ajouter({txt("Nom", EnTete), txt("Prénom", EnTete), txt("E-mail", EnTete), txt("Login", EnTete),
                      txt("Rôle", EnTete), txt("Compétitions actives", EnTete), txt("Compétitions gérées", EnTete),
                      txt("Charge", EnTete), txt("Compétitions actives (dates)", EnTete)});
    for (int i = 0; i < selection.size(); ++i) {
        const Employe &e = selection.at(i);
        employes.ajouter({txt(e.getNom()), txt(e.getPrenom()), txt(e.getEmail()), txt(e.getLogin()),
                          txt(e.libelleRole()), nb(Employe::charge(e.getId(), competitions)),
                          nb(Employe::nombreGerees(e.getId(), competitions)), txt(categorie(e)),
                          txt(competitionsActives(e))});
    }

    // ---------------------------------------------------------------- Feuille 2 : Statistiques
    Feuille stats;
    stats.nom = "Statistiques";
    stats.largeurs << 38 << 14 << 14;
    stats.ajouter({txt("HackTime — Statistiques des employés", Titre)});
    stats.ajouter({txt("Généré le " + maintenant + " par " + auteur, Sous)});
    stats.vide();
    stats.ajouter({txt("Indicateur", EnTete), txt("Valeur", EnTete)});
    stats.ajouter({txt("Employés dans ce rapport"), nb(n.total)});
    stats.ajouter({txt("Administrateurs"), nb(n.administrateurs)});
    stats.ajouter({txt("Organisateurs"), nb(n.organisateurs)});
    stats.ajouter({txt("Membres du jury"), nb(n.jury)});
    stats.ajouter({txt("Compétitions actives"), nb(n.competitionsActives)});
    stats.ajouter({txt("Compétitions actives sans responsable"), nb(n.sansResponsable)});
    stats.ajouter({txt("Employés en alerte de charge"), nb(n.alertes)});
    stats.ajouter({txt(QString("Maximum de compétitions actives par employé")), nb(Employe::MAX_ACTIVES)});

    // répartitions : nombre d'employés + part (format pourcentage)
    const QList<QPair<QString, QList<QPair<QString, int> > > > repartitions =
        { qMakePair(QString("Répartition par rôle"), repartitionRoles()),
          qMakePair(QString("Répartition par charge"), repartitionCharge()) };
    for (int r = 0; r < repartitions.size(); ++r) {
        stats.vide();
        stats.ajouter({txt(repartitions.at(r).first, Gras)});
        stats.ajouter({txt("Catégorie", EnTete), txt("Employés", EnTete), txt("Part", EnTete)});
        const QList<QPair<QString, int> > &donnees = repartitions.at(r).second;
        for (int i = 0; i < donnees.size(); ++i)
            stats.ajouter({txt(donnees.at(i).first), nb(donnees.at(i).second),
                           nb(n.total > 0 ? double(donnees.at(i).second) / n.total : 0.0, Pourcent)});
        stats.ajouter({txt("Total", TexteAlt), nb(n.total, NombreAlt), nb(n.total > 0 ? 1.0 : 0.0, Pourcent)});
    }

    const QList<Alerte> alertes = Employe::alertes(selection, competitions);
    stats.vide();
    stats.ajouter({txt("Alertes de charge", Gras)});
    if (alertes.isEmpty())
        stats.ajouter({txt("Aucune alerte : la gestion des compétitions est bien répartie.", Sous)});
    for (int i = 0; i < alertes.size(); ++i)
        stats.ajouter({txt(alertes.at(i).message)});

    // ---------------------------------------------------------------- Feuille 3 : Compétitions
    Feuille comps;
    comps.nom = "Compétitions";
    comps.largeurs << 30 << 22 << 13 << 13 << 13 << 13 << 40 << 14;
    comps.ajouter({txt("HackTime — Compétitions et responsables", Titre)});
    comps.ajouter({txt("Responsables lus dans la table GERER · généré le " + maintenant, Sous)});
    comps.vide();
    comps.ligneFiltre = 3;
    comps.colonnesFiltre = 8;
    comps.figerEnTete = true;
    comps.ajouter({txt("Compétition", EnTete), txt("Thème", EnTete), txt("Début", EnTete), txt("Fin", EnTete),
                   txt("Statut", EnTete), txt("Mode", EnTete), txt("Responsable(s)", EnTete),
                   txt("Nb responsables", EnTete)});
    for (int i = 0; i < competitions.size(); ++i) {
        const CompetitionGeree &c = competitions.at(i);
        comps.ajouter({txt(c.nom), txt(c.theme), Cellule{c.dateDebut, Date}, Cellule{c.dateFin, Date},
                       txt(c.libelleStatut()), txt(c.libelleMode()), txt(nomsResponsables(c)),
                       nb(c.responsables.size())});
    }

    // ---------------------------------------------------------------- assemblage du .xlsx
    const QList<Feuille> feuilles = {employes, stats, comps};
    QZipWriter zip(chemin);
    if (zip.status() != QZipWriter::NoError) {
        if (erreur)
            *erreur = "Impossible d'écrire le fichier. Fermez-le dans Excel s'il est ouvert, puis réessayez.";
        return false;
    }
    zip.setCompressionPolicy(QZipWriter::AutoCompress);

    QString types = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                    "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
                    "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
                    "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
                    "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
                    "<Override PartName=\"/xl/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\"/>"
                    "<Override PartName=\"/docProps/core.xml\" ContentType=\"application/vnd.openxmlformats-package.core-properties+xml\"/>";
    QString classeur = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                       "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
                       "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"><sheets>";
    QString liens = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                    "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">";
    QString noms;
    for (int i = 0; i < feuilles.size(); ++i) {
        types += QString("<Override PartName=\"/xl/worksheets/sheet%1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>").arg(i + 1);
        classeur += QString("<sheet name=\"%1\" sheetId=\"%2\" r:id=\"rId%2\"/>").arg(xml(feuilles.at(i).nom)).arg(i + 1);
        liens += QString("<Relationship Id=\"rId%1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet%1.xml\"/>").arg(i + 1);
        zip.addFile(QString("xl/worksheets/sheet%1.xml").arg(i + 1), feuilles.at(i).contenu());
    }
    // filtres automatiques : nom défini caché attendu par Excel
    QString nomsDefinis;
    for (int i = 0; i < feuilles.size(); ++i) {
        const Feuille &f = feuilles.at(i);
        if (f.ligneFiltre >= 0 && f.lignes.size() > f.ligneFiltre + 1)
            nomsDefinis += QString("<definedName name=\"_xlnm._FilterDatabase\" localSheetId=\"%1\" hidden=\"1\">'%2'!$A$%3:$%4$%5</definedName>")
                               .arg(i).arg(xml(f.nom)).arg(f.ligneFiltre + 1).arg(colonne(f.colonnesFiltre - 1)).arg(f.lignes.size());
    }
    classeur += "</sheets>";
    if (!nomsDefinis.isEmpty())
        classeur += "<definedNames>" + nomsDefinis + "</definedNames>";
    classeur += "</workbook>";
    liens += QString("<Relationship Id=\"rId%1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/>")
                 .arg(feuilles.size() + 1);
    liens += "</Relationships>";
    types += "</Types>";

    zip.addFile("[Content_Types].xml", types.toUtf8());
    zip.addFile("_rels/.rels",
                "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
                "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"xl/workbook.xml\"/>"
                "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/package/2006/relationships/metadata/core-properties\" Target=\"docProps/core.xml\"/>"
                "</Relationships>");
    zip.addFile("docProps/core.xml",
                QString("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
                        "<cp:coreProperties xmlns:cp=\"http://schemas.openxmlformats.org/package/2006/metadata/core-properties\" "
                        "xmlns:dc=\"http://purl.org/dc/elements/1.1/\" xmlns:dcterms=\"http://purl.org/dc/terms/\" "
                        "xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\">"
                        "<dc:title>HackTime - Employés</dc:title><dc:creator>%1</dc:creator>"
                        "<dcterms:created xsi:type=\"dcterms:W3CDTF\">%2</dcterms:created>"
                        "</cp:coreProperties>")
                    .arg(xml(auteur), QDateTime::currentDateTimeUtc().toString(Qt::ISODate)).toUtf8());
    zip.addFile("xl/workbook.xml", classeur.toUtf8());
    zip.addFile("xl/_rels/workbook.xml.rels", liens.toUtf8());
    zip.addFile("xl/styles.xml", styles());
    zip.close();

    if (zip.status() != QZipWriter::NoError) {
        if (erreur)
            *erreur = "L'écriture du fichier Excel a échoué.";
        return false;
    }
    return true;
}
