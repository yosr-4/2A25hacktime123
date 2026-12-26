#include "porteaccueil.h"

#include <QDebug>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTimer>

// Texte compatible Arduino : majuscules, sans accents, 16 caractères au plus.
static QString texteCarte(const QString &t)
{
    QString s = t.toUpper().normalized(QString::NormalizationForm_D);
    s.remove(QRegularExpression("[^\\x20-\\x7E]"));
    s.remove('|');
    return s.left(16);
}

static QSqlDatabase baseOracle()
{
    return QSqlDatabase::database();
}

static bool baseOuverte()
{
    const QSqlDatabase db = baseOracle();
    return db.isValid() && db.isOpen();
}

// Une ligne dans JOURNAL_PORTE (idParticipant <= 0 : code inconnu ou invalide).
static void journaliser(int idParticipant, const QString &code, const QString &resultat)
{
    QSqlQuery q(baseOracle());
    if (idParticipant > 0) {
        q.prepare("INSERT INTO JOURNAL_PORTE (ID_ENTREE, ID_PARTICIPANT, CODE_SAISI, RESULTAT, DATE_ENTREE) "
                  "VALUES (SEQ_JOURNAL_PORTE.NEXTVAL, ?, ?, ?, SYSDATE)");
        q.addBindValue(idParticipant);
    } else {
        q.prepare("INSERT INTO JOURNAL_PORTE (ID_ENTREE, ID_PARTICIPANT, CODE_SAISI, RESULTAT, DATE_ENTREE) "
                  "VALUES (SEQ_JOURNAL_PORTE.NEXTVAL, NULL, ?, ?, SYSDATE)");
    }
    q.addBindValue(code.left(20));
    q.addBindValue(resultat);
    if (!q.exec()) qDebug() << "Journal porte impossible :" << q.lastError().text();
}

PorteAccueil::PorteAccueil(QObject *parent)
    : QObject(parent)
{
}

bool PorteAccueil::connecter()
{
    const bool dejaConnecte = m_arduino.estConnecte();
    const bool ok = dejaConnecte || m_arduino.connect_arduino() == 0;
    if (!ok) return false;
    if (!dejaConnecte) m_depuisConnexion.start();
    if (!m_ecoute) {
        // Le clavier envoie « K|123456 » : on lit les lignes reçues.
        connect(m_arduino.getserial(), &QSerialPort::readyRead, this, &PorteAccueil::lireSerie);
        m_ecoute = true;
    }
    return true;
}

void PorteAccueil::deconnecter()
{
    m_arduino.close_arduino();
    m_tampon.clear();
}

QString PorteAccueil::etat() const
{
    if (!m_arduino.estConnecte()) return "Borne non connectée (Arduino absent)";
    return "Borne connectée (" + m_arduino.getarduino_port_name() + ")";
}

void PorteAccueil::lireSerie()
{
    m_tampon += m_arduino.read_from_arduino();
    int fin = 0;
    while ((fin = m_tampon.indexOf('\n')) >= 0) {
        const QString ligne = QString::fromLatin1(m_tampon.left(fin)).trimmed();
        m_tampon.remove(0, fin + 1);
        if (ligne.isEmpty()) continue;
        qDebug() << "Arduino recu :" << ligne;
        emit ligneRecue(ligne);
        if (ligne.startsWith("D|")) emit saisieClavier(ligne.mid(2).trimmed());
        else if (ligne.startsWith("K|")) traiterCode(ligne.mid(2).trimmed());
    }
}

bool PorteAccueil::envoyer(const QString &ligne)
{
    if (!m_arduino.estConnecte()) return false;
    const QByteArray octets = (ligne + "\n").toLatin1();

    // Juste après l'ouverture du port, l'Arduino Uno redémarre : un message envoyé trop tôt est perdu.
    const qint64 ecoule = m_depuisConnexion.isValid() ? m_depuisConnexion.elapsed() : 5000;
    if (ecoule < 2500) {
        QTimer::singleShot(int(2500 - ecoule), this, [this, octets]() {
            m_arduino.write_to_arduino(octets);
        });
        return true;
    }
    return m_arduino.write_to_arduino(octets) == 0;
}

void PorteAccueil::assurerTables()
{
    static bool fait = false;
    if (fait || !baseOuverte()) return;
    QSqlDatabase db = baseOracle();

    auto existe = [&](const QString &vue, const QString &colonne, const QString &nom) {
        QSqlQuery q(db);
        q.prepare(QString("SELECT COUNT(*) FROM %1 WHERE %2 = ?").arg(vue, colonne));
        q.addBindValue(nom);
        return q.exec() && q.next() && q.value(0).toInt() > 0;
    };
    auto executer = [&](const QString &sql) {
        QSqlQuery q(db);
        if (!q.exec(sql)) qDebug() << "SQL impossible :" << q.lastError().text();
    };

    if (!existe("user_tables", "table_name", "ACCUEIL_EQUIPE"))
        executer("CREATE TABLE ACCUEIL_EQUIPE ("
                 " ID_EQUIPE NUMBER PRIMARY KEY,"
                 " DATE_ARRIVEE DATE DEFAULT SYSDATE NOT NULL,"
                 " CONSTRAINT FK_ACCUEIL_EQUIPE FOREIGN KEY (ID_EQUIPE)"
                 "   REFERENCES EQUIPE (ID_EQUIPE) ON DELETE CASCADE)");

    // Le code d'accès est une colonne de PARTICIPANT (6 chiffres, unique).
    bool colonneExiste = false;
    {
        QSqlQuery q(db);
        colonneExiste = q.exec("SELECT COUNT(*) FROM user_tab_columns "
                               "WHERE table_name = 'PARTICIPANT' AND column_name = 'CODE_ACCES'")
                        && q.next() && q.value(0).toInt() > 0;
    }
    if (!colonneExiste) {
        executer("ALTER TABLE PARTICIPANT ADD (CODE_ACCES VARCHAR2(6))");
        executer("ALTER TABLE PARTICIPANT ADD CONSTRAINT UQ_PARTICIPANT_CODE_ACCES UNIQUE (CODE_ACCES)");
        executer("ALTER TABLE PARTICIPANT ADD CONSTRAINT CK_PARTICIPANT_CODE_ACCES "
                 "CHECK (CODE_ACCES IS NULL OR REGEXP_LIKE(CODE_ACCES, '^[0-9]{6}$'))");
        // Ancienne version : les codes étaient dans CODE_ACCES_PARTICIPANT -> on les récupère.
        if (existe("user_tables", "table_name", "CODE_ACCES_PARTICIPANT"))
            executer("UPDATE PARTICIPANT p SET p.CODE_ACCES = "
                     "(SELECT a.CODE_ACCES FROM CODE_ACCES_PARTICIPANT a WHERE a.ID_PARTICIPANT = p.ID_PARTICIPANT) "
                     "WHERE p.CODE_ACCES IS NULL AND EXISTS "
                     "(SELECT 1 FROM CODE_ACCES_PARTICIPANT a WHERE a.ID_PARTICIPANT = p.ID_PARTICIPANT)");
    }

    // Date ET heure de la dernière entrée acceptée (TIMESTAMP(0) : SQL Developer affiche l'heure directement).
    {
        QSqlQuery q(db);
        QString type;
        if (q.exec("SELECT DATA_TYPE FROM user_tab_columns "
                   "WHERE table_name = 'PARTICIPANT' AND column_name = 'DATE_ENTREE'") && q.next())
            type = q.value(0).toString().toUpper();
        if (type.isEmpty())
            executer("ALTER TABLE PARTICIPANT ADD (DATE_ENTREE TIMESTAMP(0))");
        else if (type == "DATE")   // ancienne version : DATE s'affiche sans l'heure -> on convertit
            executer("ALTER TABLE PARTICIPANT MODIFY (DATE_ENTREE TIMESTAMP(0))");
    }

    if (!existe("user_sequences", "sequence_name", "SEQ_JOURNAL_PORTE"))
        executer("CREATE SEQUENCE SEQ_JOURNAL_PORTE START WITH 1 INCREMENT BY 1 NOCACHE");

    if (!existe("user_tables", "table_name", "JOURNAL_PORTE"))
        executer("CREATE TABLE JOURNAL_PORTE ("
                 " ID_ENTREE NUMBER PRIMARY KEY,"
                 " ID_PARTICIPANT NUMBER,"
                 " CODE_SAISI VARCHAR2(20),"
                 " RESULTAT VARCHAR2(30) NOT NULL,"
                 " DATE_ENTREE DATE DEFAULT SYSDATE NOT NULL,"
                 " CONSTRAINT FK_JOURNAL_PORTE_PART FOREIGN KEY (ID_PARTICIPANT)"
                 "   REFERENCES PARTICIPANT (ID_PARTICIPANT) ON DELETE SET NULL)");

    fait = true;
}

int PorteAccueil::genererCodesManquants()
{
    if (!baseOuverte()) return 0;
    assurerTables();
    QSqlDatabase db = baseOracle();

    QList<int> ids;
    QSqlQuery q(db);
    if (!q.exec("SELECT ID_PARTICIPANT FROM PARTICIPANT "
                "WHERE CODE_ACCES IS NULL "
                "ORDER BY ID_PARTICIPANT")) {
        qDebug() << "Lecture des participants sans code impossible :" << q.lastError().text();
        return 0;
    }
    while (q.next()) ids.append(q.value(0).toInt());

    int crees = 0;
    for (int id : ids) {
        for (int essai = 0; essai < 30; ++essai) {            // un code déjà pris : on retire un autre
            const QString code = QString::number(QRandomGenerator::global()->bounded(100000, 1000000));
            QSqlQuery ins(db);
            ins.prepare("UPDATE PARTICIPANT SET CODE_ACCES = ? WHERE ID_PARTICIPANT = ? AND CODE_ACCES IS NULL");
            ins.addBindValue(code);
            ins.addBindValue(id);
            if (ins.exec()) { ++crees; break; }
        }
    }
    return crees;
}

PorteAccueil::Resultat PorteAccueil::traiterCode(const QString &codeSaisi)
{
    Resultat r;
    r.code = codeSaisi.trimmed();

    auto refuser = [&](const QString &resultat, const QString &message) {
        r.autorise = false;
        r.message = message;
        journaliser(r.idParticipant, r.code, resultat);
        r.moteurEnvoye = envoyer("R|KO");
        emit codeTraite(r);
        return r;
    };

    if (!baseOuverte()) {
        r.message = "Base Oracle non connectée : la porte reste fermée.";
        r.moteurEnvoye = envoyer("R|KO");
        emit codeTraite(r);
        return r;
    }
    assurerTables();

    static const QRegularExpression sixChiffres("^[0-9]{6}$");
    if (!sixChiffres.match(r.code).hasMatch())
        return refuser("CODE_INVALIDE", "Code invalide (6 chiffres attendus) : la porte reste fermée.");

    // 1) le code existe-t-il, et à quel participant / équipe / compétition appartient-il ?
    QSqlQuery q(baseOracle());
    q.prepare("SELECT p.ID_PARTICIPANT, p.PRENOM, p.NOM, p.ID_EQUIPE, e.NOM_EQUIPE, c.NOM, c.STATUT "
              "FROM PARTICIPANT p "
              "LEFT JOIN EQUIPE e ON e.ID_EQUIPE = p.ID_EQUIPE "
              "LEFT JOIN COMPETITION c ON c.ID_COMPETITION = e.ID_COMPETITION "
              "WHERE p.CODE_ACCES = ?");
    q.addBindValue(r.code);
    if (!q.exec() || !q.next())
        return refuser("CODE_INCONNU", "Code inconnu : la porte reste fermée.");

    r.idParticipant = q.value(0).toInt();
    r.participant = (q.value(1).toString().trimmed() + " " + q.value(2).toString().trimmed()).trimmed();
    const int idEquipe = q.value(3).toInt();
    r.equipe = q.value(4).toString().trimmed();
    const QString competition = q.value(5).toString().trimmed();
    const QString statut = q.value(6).toString().toUpper();

    // 2) la compétition de son équipe accepte-t-elle encore des arrivées ?
    if (idEquipe > 0 && (statut.startsWith("TERMIN") || statut.startsWith("ANNUL")))
        return refuser("COMPETITION_CLOSE",
                       QString("%1 : la compétition « %2 » est %3, la porte reste fermée.")
                           .arg(r.participant, competition, statut.toLower()));

    // 3) autorisé : on note l'arrivée de son équipe (une seule fois) puis on ouvre
    if (idEquipe > 0) {
        QSqlQuery a(baseOracle());
        a.prepare("INSERT INTO ACCUEIL_EQUIPE (ID_EQUIPE, DATE_ARRIVEE) "
                  "SELECT ?, SYSDATE FROM DUAL "
                  "WHERE NOT EXISTS (SELECT 1 FROM ACCUEIL_EQUIPE WHERE ID_EQUIPE = ?)");
        a.addBindValue(idEquipe);
        a.addBindValue(idEquipe);
        if (!a.exec()) qDebug() << "Arrivée d'équipe non enregistrée :" << a.lastError().text();
    }

    // 4) date et heure d'entrée du participant dans PARTICIPANT.DATE_ENTREE (visible dans SQL Developer)
    {
        QSqlQuery u(baseOracle());
        u.prepare("UPDATE PARTICIPANT SET DATE_ENTREE = SYSDATE WHERE ID_PARTICIPANT = ?");
        u.addBindValue(r.idParticipant);
        if (!u.exec()) qDebug() << "DATE_ENTREE non enregistrée :" << u.lastError().text();
        else qDebug() << "DATE_ENTREE mise à jour pour le participant" << r.idParticipant;
    }

    r.autorise = true;
    journaliser(r.idParticipant, r.code, "AUTORISE");
    r.moteurEnvoye = envoyer("R|OK|" + texteCarte(r.participant));
    r.message = QString("%1 (%2) : accès autorisé, ")
                    .arg(r.participant, r.equipe.isEmpty() ? QString("sans équipe") : r.equipe)
              + (r.moteurEnvoye ? "porte ouverte." : "porte non connectée (Arduino absent).");
    emit codeTraite(r);
    return r;
}

QList<QStringList> PorteAccueil::dernieresEntrees(int max)
{
    QList<QStringList> lignes;
    if (!baseOuverte()) return lignes;
    assurerTables();

    QSqlQuery q(baseOracle());
    q.prepare("SELECT * FROM ("
              " SELECT TO_CHAR(j.DATE_ENTREE, 'DD/MM HH24:MI:SS'),"
              "        NVL(TRIM(p.PRENOM || ' ' || p.NOM), '-'),"
              "        NVL(e.NOM_EQUIPE, '-'),"
              "        j.RESULTAT"
              " FROM JOURNAL_PORTE j"
              " LEFT JOIN PARTICIPANT p ON p.ID_PARTICIPANT = j.ID_PARTICIPANT"
              " LEFT JOIN EQUIPE e ON e.ID_EQUIPE = p.ID_EQUIPE"
              " ORDER BY j.DATE_ENTREE DESC, j.ID_ENTREE DESC"
              ") WHERE ROWNUM <= ?");
    q.addBindValue(max);
    if (!q.exec()) {
        qDebug() << "Lecture du journal impossible :" << q.lastError().text();
        return lignes;
    }
    while (q.next())
        lignes.append({q.value(0).toString(), q.value(1).toString(), q.value(2).toString(), q.value(3).toString()});
    return lignes;
}

QList<QStringList> PorteAccueil::listerCodes()
{
    QList<QStringList> lignes;
    if (!baseOuverte()) return lignes;
    assurerTables();

    QSqlQuery q(baseOracle());
    if (!q.exec("SELECT TRIM(p.PRENOM || ' ' || p.NOM), NVL(e.NOM_EQUIPE, '-'), NVL(p.CODE_ACCES, '-') "
                "FROM PARTICIPANT p "
                "LEFT JOIN EQUIPE e ON e.ID_EQUIPE = p.ID_EQUIPE "
                "ORDER BY e.NOM_EQUIPE, p.NOM, p.PRENOM")) {
        qDebug() << "Lecture des codes impossible :" << q.lastError().text();
        return lignes;
    }
    while (q.next())
        lignes.append({q.value(0).toString(), q.value(1).toString(), q.value(2).toString()});
    return lignes;
}
