#include "rapportemploye.h"

#include <QDate>
#include <QDateTime>
#include <QFile>
#include <QLocale>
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

// Contrat de travail PDF d'un seul employé : uniquement ses données (rien sur les autres employés).
// Seules les informations présentes dans la base sont utilisées (aucun salaire ni date inventés).
bool RapportEmploye::exporterFichePdf(const Employe &e, const QString &chemin)
{
    const QDate aujourdhui = QDate::currentDate();
    const QString dateLongue = QLocale(QLocale::French).toString(aujourdhui, "d MMMM yyyy");
    QList<CompetitionGeree> gerees;
    for (int i = 0; i < competitions.size(); ++i) {
        if (competitions.at(i).responsables.contains(e.getId()))
            gerees << competitions.at(i);
    }
    const QList<CompetitionGeree> jury = CompetitionGeree::jugeesPar(e.getId());
    const QMap<int, int> equipes = CompetitionGeree::nombreEquipes();
    const QMap<int, int> ateliers = CompetitionGeree::nombreAteliers();
    const QList<Notification> historique = Notification::historiqueDe(e.getLogin(), e.nomComplet(), 10);
    const int actives = Employe::charge(e.getId(), competitions);
    const QString etat = categorie(e);
    const QMap<QString, QString> libellesAcces = {
        {"TOUT", "l'ensemble de l'application"}, {"COMPETITIONS", "la gestion des compétitions"},
        {"EQUIPES", "la gestion des équipes"}, {"PARTICIPANTS", "la gestion des participants"},
        {"ATELIERS", "la gestion des ateliers"}, {"EMPLOYES", "la gestion des employés"}};
    const QString codeAcces = Employe::acces(e.getId());
    const QString acces = libellesAcces.value(codeAcces, "les fonctions prévues pour son rôle");
    // référence du contrat : initiales + date (l'identifiant interne n'est pas affiché)
    const QString reference = QString("HT-CT-%1-%2").arg(aujourdhui.toString("yyyyMMdd"), e.initiales());

    QString fonction;
    QString missions;
    if (e.getRole() == "ADMINISTRATEUR") {
        fonction = "Administrateur de la plateforme HackTime";
        missions = "superviser l'ensemble de la plateforme, gérer les comptes des collaborateurs et veiller au bon "
                   "déroulement des compétitions organisées";
    } else if (e.getRole() == "JURY") {
        fonction = "Membre du jury";
        missions = "évaluer en toute impartialité les projets présentés lors des compétitions qui lui sont confiées ; "
                   "à ce titre, il ne peut pas assurer la gestion d'une compétition";
    } else {
        fonction = "Organisateur de compétitions";
        missions = "préparer, coordonner et suivre les compétitions dont il/elle assure la responsabilité, en lien "
                   "avec les équipes, les participants et les ateliers";
    }

    const QString article = "<p style=\"font-size:11pt;font-weight:bold;color:#111b2b;margin-top:6px;"
                            "margin-bottom:2px;\">%1</p>";
    const QString paragraphe = "<p align=\"justify\" style=\"font-size:10pt;line-height:118%;color:#1d2433;"
                               "margin-top:1px;margin-bottom:2px;\">%1</p>";
    QString html;

    // ---- en-tête : employeur + référence
    html += QString("<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\"><tr>"
                    "<td valign=\"top\"><span style=\"font-size:20pt;font-weight:bold;color:%1;\">Hack</span>"
                    "<span style=\"font-size:20pt;font-weight:bold;color:#f07c1b;\">Time</span><br>"
                    "<span style=\"font-size:7.5pt;color:#5a6782;\">GESTION INTELLIGENTE DE HACKATHONS</span></td>"
                    "<td align=\"right\" valign=\"top\" style=\"font-size:8.5pt;color:#5a6782;\">"
                    "Référence : <b style=\"color:#111b2b;\">%2</b><br>Édité le %3</td></tr></table>")
                .arg(MARINE, reference, aujourdhui.toString("dd/MM/yyyy"));
    html += QString("<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\" style=\"margin-top:8px;\"><tr>"
                    "<td bgcolor=\"%1\" height=\"2\" style=\"font-size:1pt;\"></td></tr></table>").arg(MARINE);

    // ---- titre
    html += QString("<p align=\"center\" style=\"font-size:21pt;font-weight:bold;color:%1;margin-top:14px;"
                    "margin-bottom:0px;letter-spacing:2px;\">CONTRAT DE TRAVAIL</p>"
                    "<p align=\"center\" style=\"font-size:10pt;color:#5a6782;margin-top:2px;\">"
                    "Fonction : %2</p>").arg(MARINE, esc(fonction));

    // ---- parties
    html += "<p style=\"font-size:10.5pt;font-weight:bold;color:#111b2b;margin-top:10px;\">ENTRE LES SOUSSIGNÉS :</p>";
    html += QString("<table width=\"100%\" cellspacing=\"0\" cellpadding=\"10\"><tr>"
                    "<td width=\"50%\" bgcolor=\"#f5f7fb\" valign=\"top\" style=\"font-size:10pt;\">"
                    "<b>L'employeur</b><br>HackTime — plateforme de gestion de hackathons<br>"
                    "représenté par <b>%1</b>,<br>ci-après dénommé « <i>l'Employeur</i> »</td>"
                    "<td width=\"50%\" bgcolor=\"#f5f7fb\" valign=\"top\" style=\"font-size:10pt;\">"
                    "<b>L'employé(e)</b><br>%2 <b>%3</b> %4<br>adresse e-mail : %5<br>"
                    "ci-après dénommé(e) « <i>l'Employé(e)</i> »</td></tr></table>")
                .arg(esc(auteur), esc(e.getPrenom()), esc(e.getNom().toUpper()), QString(), esc(e.getEmail()));
    html += QString(paragraphe).arg("Il a été convenu et arrêté ce qui suit :");

    // ---- articles
    html += QString(article).arg("Article 1 — Engagement et fonction");
    html += QString(paragraphe).arg(
        QString("L'Employeur engage l'Employé(e), qui l'accepte, en qualité de <b>%1</b> (rôle « %2 » dans "
                "l'application HackTime).").arg(esc(fonction), esc(e.libelleRole())));

    html += QString(article).arg("Article 2 — Missions");
    QString texteMissions = QString("L'Employé(e) a pour mission de %1.").arg(missions);
    if (!gerees.isEmpty()) {
        QStringList noms;
        for (int i = 0; i < gerees.size(); ++i)
            noms << "« " + esc(gerees.at(i).nom) + " »";
        texteMissions += QString(" À la date du présent contrat, il/elle assure la responsabilité de <b>%1 "
                                 "compétition(s)</b> : %2 (détail en annexe).").arg(gerees.size()).arg(noms.join(", "));
    }
    if (!jury.isEmpty())
        texteMissions += QString(" Il/elle siège également au jury de <b>%1 compétition(s)</b>.").arg(jury.size());
    html += QString(paragraphe).arg(texteMissions);

    html += QString(article).arg("Article 3 — Accès au système d'information");
    html += QString(paragraphe).arg(
        QString("Pour l'exercice de ses fonctions, l'Employé(e) dispose d'un compte personnel dans l'application "
                "HackTime, identifié par le login <b>%1</b>, lui donnant accès à %2. Le mot de passe associé est "
                "strictement personnel et confidentiel : il ne figure pas dans le présent document et ne doit "
                "jamais être communiqué à un tiers. En cas d'oubli, il est réinitialisé par un code envoyé à "
                "l'adresse e-mail de l'Employé(e).").arg(esc(e.getLogin()), esc(acces)));

    html += QString(article).arg("Article 4 — Organisation et charge de travail");
    html += QString(paragraphe).arg(
        e.peutGerer()
            ? QString("Afin de garantir la qualité du suivi, l'Employé(e) ne peut pas gérer plus de <b>%1 "
                      "compétitions actives</b> (planifiées ou en cours) simultanément, ni deux compétitions qui se "
                      "déroulent aux mêmes dates. À la date du présent contrat, sa charge est de <b>%2 / %1</b> "
                      "(état : <b>%3</b>).").arg(Employe::MAX_ACTIVES).arg(actives).arg(esc(etat))
            : QString("En sa qualité de membre du jury, et afin de préserver son impartialité, l'Employé(e) ne peut "
                      "se voir confier la gestion d'aucune compétition."));

    html += QString(article).arg("Article 5 — Obligations et confidentialité");
    html += QString(paragraphe).arg(
        "L'Employé(e) s'engage à exécuter ses missions avec loyauté et diligence, à respecter les règles "
        "d'utilisation de l'application et à garder confidentielles les informations dont il/elle a connaissance "
        "dans le cadre de ses fonctions, notamment les données personnelles des participants et des équipes. "
        "Toute action réalisée dans l'application est enregistrée dans son journal (historique en annexe).");

    html += QString(article).arg("Article 6 — Prise d'effet");
    html += QString(paragraphe).arg(
        QString("Le présent contrat prend effet à la date de sa signature par les deux parties. Toute modification "
                "de la fonction ou des missions de l'Employé(e) fera l'objet d'un avenant."));

    // ---- signatures
    html += QString("<p style=\"font-size:10pt;margin-top:10px;\">Fait en deux exemplaires originaux, le %1.</p>")
                .arg(esc(dateLongue));
    html += QString("<table width=\"100%\" cellspacing=\"10\" cellpadding=\"9\" style=\"margin-top:2px;\"><tr>"
                    "<td width=\"50%\" valign=\"top\" style=\"border:1px solid #c9d1e0;font-size:10pt;\">"
                    "<b>L'Employeur</b><br><span style=\"color:#5a6782;\">HackTime, représenté par %1</span><br>"
                    "<i style=\"color:#8a94a8;\">« Lu et approuvé »</i><br><br>Signature :</td>"
                    "<td width=\"50%\" valign=\"top\" style=\"border:1px solid #c9d1e0;font-size:10pt;\">"
                    "<b>L'Employé(e)</b><br><span style=\"color:#5a6782;\">%2</span><br>"
                    "<i style=\"color:#8a94a8;\">« Lu et approuvé »</i><br><br>Signature :</td>"
                    "</tr></table>").arg(esc(auteur), esc(e.nomComplet()));

    // ---- annexe : compétitions confiées et historique (nouvelle page)
    html += "<p style=\"page-break-before:always;font-size:15pt;font-weight:bold;color:#111b2b;\">"
            "Annexe — Compétitions confiées et historique</p>";
    html += QString("<p style=\"font-size:9.5pt;color:#5a6782;\">Annexe au contrat %1 de %2.</p>")
                .arg(reference, esc(e.nomComplet()));

    html += "<p style=\"font-size:11.5pt;font-weight:bold;color:#111b2b;\">A. Compétitions gérées</p>";
    if (gerees.isEmpty()) {
        html += "<p style=\"font-size:10pt;color:#8a94a8;\">Aucune compétition confiée à ce jour.</p>";
    } else {
        html += "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"6\">";
        html += enTeteTableau(QStringList() << "Compétition" << "Thème" << "Dates" << "Statut" << "Mode"
                                            << "Équipes" << "Ateliers",
                              QList<int>() << 20 << 16 << 21 << 11 << 11 << 10 << 11);
        for (int i = 0; i < gerees.size(); ++i) {
            const CompetitionGeree &c = gerees.at(i);
            const QString fond = (i % 2 == 0) ? "#ffffff" : "#f6f8fc";
            html += QString("<tr><td bgcolor=\"%1\" style=\"font-size:9pt;\"><b>%2</b></td>"
                            "<td bgcolor=\"%1\" style=\"font-size:9pt;\">%3</td>"
                            "<td bgcolor=\"%1\" style=\"font-size:9pt;\">%4</td>"
                            "<td nowrap bgcolor=\"%1\" style=\"font-size:9pt;\">%5</td>"
                            "<td nowrap bgcolor=\"%1\" style=\"font-size:9pt;\">%6</td>"
                            "<td bgcolor=\"%1\" align=\"center\" style=\"font-size:9pt;\">%7</td>"
                            "<td bgcolor=\"%1\" align=\"center\" style=\"font-size:9pt;\">%8</td></tr>")
                        .arg(fond, esc(c.nom), esc(c.theme), esc(c.periode()), esc(c.libelleStatut()),
                             esc(c.libelleMode()))
                        .arg(equipes.value(c.id)).arg(ateliers.value(c.id));
        }
        html += "</table>";
    }

    if (!jury.isEmpty()) {
        html += "<p style=\"font-size:11.5pt;font-weight:bold;color:#111b2b;\">B. Compétitions jugées (jury)</p>"
                "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"6\">";
        html += enTeteTableau(QStringList() << "Compétition" << "Thème" << "Dates" << "Statut",
                              QList<int>() << 30 << 25 << 28 << 17);
        for (int i = 0; i < jury.size(); ++i) {
            const CompetitionGeree &c = jury.at(i);
            const QString fond = (i % 2 == 0) ? "#ffffff" : "#f6f8fc";
            html += QString("<tr><td bgcolor=\"%1\" style=\"font-size:9pt;\"><b>%2</b></td>"
                            "<td bgcolor=\"%1\" style=\"font-size:9pt;\">%3</td>"
                            "<td bgcolor=\"%1\" style=\"font-size:9pt;\">%4</td>"
                            "<td bgcolor=\"%1\" style=\"font-size:9pt;\">%5</td></tr>")
                        .arg(fond, esc(c.nom), esc(c.theme), esc(c.periode()), esc(c.libelleStatut()));
        }
        html += "</table>";
    }

    html += QString("<p style=\"font-size:11.5pt;font-weight:bold;color:#111b2b;\">%1. Historique récent</p>")
                .arg(jury.isEmpty() ? "B" : "C");
    if (historique.isEmpty()) {
        html += "<p style=\"font-size:10pt;color:#8a94a8;\">Aucune action enregistrée.</p>";
    } else {
        html += "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"6\">";
        html += enTeteTableau(QStringList() << "Date" << "Action" << "Détail" << "Par",
                              QList<int>() << 17 << 14 << 53 << 16);
        for (int i = 0; i < historique.size(); ++i) {
            const Notification &n = historique.at(i);
            const QString fond = (i % 2 == 0) ? "#ffffff" : "#f6f8fc";
            html += QString("<tr><td bgcolor=\"%1\" style=\"font-size:9pt;\">%2</td>"
                            "<td bgcolor=\"%1\" style=\"font-size:9pt;\">%3</td>"
                            "<td bgcolor=\"%1\" style=\"font-size:9pt;\">%4</td>"
                            "<td bgcolor=\"%1\" style=\"font-size:9pt;color:#5a6782;\">%5</td></tr>")
                        .arg(fond, n.getDate().toString("dd/MM/yyyy HH:mm"),
                             esc(n.getAction().toLower().replace('_', ' ')), esc(n.getMessage()), esc(n.getAuteur()));
        }
        html += "</table>";
    }
    html += QString("<p style=\"font-size:8pt;color:#8a94a8;margin-top:16px;\">Document confidentiel — il contient "
                    "uniquement les données de %1. Généré par HackTime (module Gestion des employés).</p>")
                .arg(esc(e.nomComplet()));

    QPrinter imprimante(QPrinter::HighResolution);
    imprimante.setOutputFormat(QPrinter::PdfFormat);
    imprimante.setOutputFileName(chemin);
    imprimante.setPageSize(QPageSize(QPageSize::A4));
    imprimante.setPageOrientation(QPageLayout::Portrait);
    // QTextDocument ajoute déjà sa propre marge (environ 2 cm) autour de chaque page
    imprimante.setPageMargins(QMarginsF(0, 0, 0, 0), QPageLayout::Millimeter);
    imprimante.setDocName("HackTime - Contrat de travail de " + e.nomComplet());

    QTextDocument document;
    document.setDefaultFont(QFont("Cambria", 10));   // police à empattements, style document officiel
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
