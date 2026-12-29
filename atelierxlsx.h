// =====================================================================
//  Écriture d'un vrai fichier Excel (.xlsx) sans bibliothèque externe, pour le module Atelier.
//  Même principe que participantui.cpp (un .xlsx est un ZIP de fichiers XML), avec en plus :
//    - des FORMULES (le classeur se recalcule si on change un montant dans Excel),
//    - des formats monétaires / pourcentage,
//    - une mise en forme conditionnelle (vert = rentable, rouge = déficitaire).
//  Header seul : rien à ajouter dans la liste SOURCES du .pro.
// =====================================================================
#ifndef ATELIERXLSX_H
#define ATELIERXLSX_H

#include <QByteArray>
#include <QFile>
#include <QList>
#include <QMetaType>
#include <QPair>
#include <QRegularExpression>
#include <QString>
#include <QVariant>
#include <algorithm>

namespace AtelierXlsx {

// Styles disponibles (index dans cellXfs de styles.xml)
enum Style {
    Normal = 0,
    Entete = 1,        // gras blanc sur fond bleu
    Montant = 2,       // 1 234,50 DT
    Pourcent = 3,      // 12,50 %
    TotalTexte = 4,    // gras sur fond gris
    TotalMontant = 5,  // gras + montant sur fond gris
    TotalPourcent = 6, // gras + pourcentage sur fond gris
    Centre = 7         // texte centré
};

struct Cellule
{
    QVariant valeur;       // nombre (int/double) ou texte ; valeur « en cache » si formule
    int style = Normal;
    QString formule;       // sans le « = », ex. « G2-F2 »
    Cellule() = default;
    Cellule(const QVariant &v, int s = Normal, const QString &f = QString()) : valeur(v), style(s), formule(f) {}
};

struct Feuille
{
    QString nom;
    QList<QList<Cellule>> lignes;   // lignes[0] = en-têtes
    QList<int> largeurs;            // largeur des colonnes (en caractères)
    int lignesFiltre = 0;           // nombre de lignes (en-tête compris) couvertes par le filtre automatique, 0 = aucun
    QString apresDonnees;           // XML brut ajouté après <sheetData> (mise en forme conditionnelle)
};

namespace detail {

inline quint32 crc32(const QByteArray &data)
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

inline void ecrire16(QByteArray &b, quint16 v) { b.append(char(v & 0xFF)); b.append(char((v >> 8) & 0xFF)); }
inline void ecrire32(QByteArray &b, quint32 v) { for (int i = 0; i < 4; ++i) b.append(char((v >> (8 * i)) & 0xFF)); }

struct EntreeZip { QString nom; QByteArray donnees; quint32 crc; quint32 offset; };

// ZIP « stocké » (sans compression) : suffisant pour un .xlsx
inline QByteArray construireZip(const QList<QPair<QString, QByteArray>> &fichiers)
{
    QByteArray zip;
    QList<EntreeZip> entrees;
    const quint16 dosTime = 0;
    const quint16 dosDate = quint16(((2026 - 1980) << 9) | (1 << 5) | 1);

    for (const auto &f : fichiers) {
        EntreeZip e;
        e.nom = f.first;
        e.donnees = f.second;
        e.crc = crc32(f.second);
        e.offset = quint32(zip.size());
        const QByteArray nom = e.nom.toUtf8();

        ecrire32(zip, 0x04034b50);
        ecrire16(zip, 20);
        ecrire16(zip, 0x0800);              // UTF-8
        ecrire16(zip, 0);                   // stockage sans compression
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

inline QString echapper(const QString &s)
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

inline QString nomColonne(int index)   // 0 -> A, 25 -> Z, 26 -> AA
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

inline bool estNombre(const QVariant &v)
{
    const int t = v.typeId();
    return t == QMetaType::Int || t == QMetaType::LongLong || t == QMetaType::Double
        || t == QMetaType::UInt || t == QMetaType::ULongLong;
}

inline QString xmlFeuille(const Feuille &f)
{
    int nbCol = 0;
    for (const QList<Cellule> &l : f.lignes) nbCol = std::max(nbCol, int(l.size()));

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
        const QList<Cellule> &ligne = f.lignes[r];
        for (int c = 0; c < ligne.size(); ++c) {
            const Cellule &cel = ligne[c];
            const QString ref = nomColonne(c) + QString::number(r + 1);
            const bool nombre = estNombre(cel.valeur);
            const QString valeur = nombre ? QString::number(cel.valeur.toDouble(), 'g', 15) : cel.valeur.toString();

            if (!cel.formule.isEmpty()) {
                // formule + valeur calculée en cache (affichée même par un lecteur qui ne recalcule pas)
                x += QString("<c r=\"%1\" s=\"%2\"%3><f>%4</f><v>%5</v></c>")
                         .arg(ref).arg(cel.style).arg(nombre ? QString() : QString(" t=\"str\""),
                                                      echapper(cel.formule), echapper(valeur));
            } else if (nombre) {
                x += QString("<c r=\"%1\" s=\"%2\"><v>%3</v></c>").arg(ref).arg(cel.style).arg(valeur);
            } else {
                x += QString("<c r=\"%1\" s=\"%2\" t=\"inlineStr\"><is><t xml:space=\"preserve\">%3</t></is></c>")
                         .arg(ref).arg(cel.style).arg(echapper(valeur));
            }
        }
        x += "</row>";
    }
    x += "</sheetData>";
    if (f.lignesFiltre > 1 && nbCol > 0)
        x += QString("<autoFilter ref=\"A1:%1%2\"/>").arg(nomColonne(nbCol - 1)).arg(f.lignesFiltre);
    x += f.apresDonnees;   // mise en forme conditionnelle (doit venir après autoFilter)
    x += "</worksheet>";
    return x;
}

}   // namespace detail

// Écrit le classeur ; renvoie false (et un message) en cas d'échec
inline bool ecrire(const QString &fichier, const QList<Feuille> &feuilles, QString *erreur = nullptr)
{
    using namespace detail;
    if (feuilles.isEmpty()) {
        if (erreur) *erreur = "Aucune feuille à écrire";
        return false;
    }

    QList<QPair<QString, QByteArray>> f;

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

    f.append({"_rels/.rels",
              QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
                         "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
                         "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"xl/workbook.xml\"/>"
                         "</Relationships>")});

    QString wb = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
                 "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
                 "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
                 "<sheets>";
    for (int i = 0; i < feuilles.size(); ++i) {
        QString nom = feuilles[i].nom;
        nom.remove(QRegularExpression("[\\\\/?*\\[\\]:]"));
        nom = nom.left(31);
        wb += QString("<sheet name=\"%1\" sheetId=\"%2\" r:id=\"rId%2\"/>").arg(echapper(nom)).arg(i + 1);
    }
    wb += "</sheets><calcPr fullCalcOnLoad=\"1\"/></workbook>";   // calcPr après sheets ; Excel recalcule à l'ouverture
    f.append({"xl/workbook.xml", wb.toUtf8()});

    QString rels = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
                   "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">";
    for (int i = 0; i < feuilles.size(); ++i)
        rels += QString("<Relationship Id=\"rId%1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet%1.xml\"/>").arg(i + 1);
    rels += QString("<Relationship Id=\"rId%1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/>").arg(feuilles.size() + 1);
    rels += "</Relationships>";
    f.append({"xl/_rels/workbook.xml.rels", rels.toUtf8()});

    // styles : voir l'énumération Style. dxfs = styles de la mise en forme conditionnelle
    // (0 = vert, 1 = rouge, 2 = orange).
    f.append({"xl/styles.xml",
              QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
                         "<styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
                         "<numFmts count=\"2\">"
                         "<numFmt numFmtId=\"164\" formatCode=\"#,##0.00&quot; DT&quot;\"/>"
                         "<numFmt numFmtId=\"165\" formatCode=\"0.0%\"/>"
                         "</numFmts>"
                         "<fonts count=\"3\">"
                         "<font><sz val=\"11\"/><name val=\"Calibri\"/></font>"
                         "<font><b/><sz val=\"11\"/><color rgb=\"FFFFFFFF\"/><name val=\"Calibri\"/></font>"
                         "<font><b/><sz val=\"11\"/><name val=\"Calibri\"/></font>"
                         "</fonts>"
                         "<fills count=\"4\">"
                         "<fill><patternFill patternType=\"none\"/></fill>"
                         "<fill><patternFill patternType=\"gray125\"/></fill>"
                         "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FF2563EB\"/><bgColor indexed=\"64\"/></patternFill></fill>"
                         "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FFE8EEF8\"/><bgColor indexed=\"64\"/></patternFill></fill>"
                         "</fills>"
                         "<borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>"
                         "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>"
                         "<cellXfs count=\"8\">"
                         "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/>"
                         "<xf numFmtId=\"0\" fontId=\"1\" fillId=\"2\" borderId=\"0\" xfId=\"0\" applyFont=\"1\" applyFill=\"1\" applyAlignment=\"1\"><alignment horizontal=\"center\" vertical=\"center\"/></xf>"
                         "<xf numFmtId=\"164\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\" applyNumberFormat=\"1\"/>"
                         "<xf numFmtId=\"165\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\" applyNumberFormat=\"1\"/>"
                         "<xf numFmtId=\"0\" fontId=\"2\" fillId=\"3\" borderId=\"0\" xfId=\"0\" applyFont=\"1\" applyFill=\"1\"/>"
                         "<xf numFmtId=\"164\" fontId=\"2\" fillId=\"3\" borderId=\"0\" xfId=\"0\" applyNumberFormat=\"1\" applyFont=\"1\" applyFill=\"1\"/>"
                         "<xf numFmtId=\"165\" fontId=\"2\" fillId=\"3\" borderId=\"0\" xfId=\"0\" applyNumberFormat=\"1\" applyFont=\"1\" applyFill=\"1\"/>"
                         "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\" applyAlignment=\"1\"><alignment horizontal=\"center\"/></xf>"
                         "</cellXfs>"
                         "<cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles>"
                         "<dxfs count=\"3\">"
                         "<dxf><font><b/><color rgb=\"FF16A34A\"/></font></dxf>"
                         "<dxf><font><b/><color rgb=\"FFD92D20\"/></font></dxf>"
                         "<dxf><font><b/><color rgb=\"FFB54708\"/></font></dxf>"
                         "</dxfs>"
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

// Mise en forme conditionnelle : texte « Rentable » / « Équilibré » / « Déficitaire » (colonne du verdict)
// et signe d'un montant (colonne du bénéfice). plage = « J2:J200 » par exemple.
inline QString reglesVerdict(const QString &plage, int &priorite)
{
    const QString xml = QString("<conditionalFormatting sqref=\"%1\">"
                   "<cfRule type=\"cellIs\" dxfId=\"0\" priority=\"%2\" operator=\"equal\"><formula>\"Rentable\"</formula></cfRule>"
                   "<cfRule type=\"cellIs\" dxfId=\"1\" priority=\"%3\" operator=\"equal\"><formula>\"Déficitaire\"</formula></cfRule>"
                   "<cfRule type=\"cellIs\" dxfId=\"2\" priority=\"%4\" operator=\"equal\"><formula>\"Équilibré\"</formula></cfRule>"
                   "</conditionalFormatting>")
                            .arg(plage).arg(priorite).arg(priorite + 1).arg(priorite + 2);
    priorite += 3;
    return xml;
}

inline QString reglesSigne(const QString &plage, int &priorite)
{
    const QString xml = QString("<conditionalFormatting sqref=\"%1\">"
                   "<cfRule type=\"cellIs\" dxfId=\"1\" priority=\"%2\" operator=\"lessThan\"><formula>0</formula></cfRule>"
                   "<cfRule type=\"cellIs\" dxfId=\"0\" priority=\"%3\" operator=\"greaterThan\"><formula>0</formula></cfRule>"
                   "</conditionalFormatting>")
                            .arg(plage).arg(priorite).arg(priorite + 1);
    priorite += 2;
    return xml;
}

}   // namespace AtelierXlsx

#endif // ATELIERXLSX_H
