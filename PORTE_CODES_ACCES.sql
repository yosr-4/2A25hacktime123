-- =====================================================================
-- PORTE D'ACCUEIL PAR CODE : le code du clavier est la colonne CODE_ACCES de PARTICIPANT
-- A executer dans Oracle SQL Developer (connexion hackathon) avec F5 (Executer le script).
-- L'application fait la meme chose toute seule au demarrage : ce script est facultatif
-- mais utile pour voir / preparer les donnees.
-- =====================================================================

-- 1) Arrivee des equipes (premiere entree d'un membre)
CREATE TABLE ACCUEIL_EQUIPE (
    ID_EQUIPE    NUMBER PRIMARY KEY,
    DATE_ARRIVEE DATE DEFAULT SYSDATE NOT NULL,
    CONSTRAINT FK_ACCUEIL_EQUIPE FOREIGN KEY (ID_EQUIPE)
        REFERENCES EQUIPE (ID_EQUIPE) ON DELETE CASCADE
);
-- (ORA-00955 : la table existe deja -> ignorer)

-- 2) Code personnel (6 chiffres, unique) : nouvelle colonne dans PARTICIPANT
--    (ORA-01430 : la colonne existe deja -> ignorer)
ALTER TABLE PARTICIPANT ADD (CODE_ACCES VARCHAR2(6));
ALTER TABLE PARTICIPANT ADD CONSTRAINT UQ_PARTICIPANT_CODE_ACCES UNIQUE (CODE_ACCES);
ALTER TABLE PARTICIPANT ADD CONSTRAINT CK_PARTICIPANT_CODE_ACCES
    CHECK (CODE_ACCES IS NULL OR REGEXP_LIKE(CODE_ACCES, '^[0-9]{6}$'));

-- 2b) Ancienne version : recuperer les codes de CODE_ACCES_PARTICIPANT (si cette table existe)
-- UPDATE PARTICIPANT p SET p.CODE_ACCES =
--     (SELECT a.CODE_ACCES FROM CODE_ACCES_PARTICIPANT a WHERE a.ID_PARTICIPANT = p.ID_PARTICIPANT)
-- WHERE p.CODE_ACCES IS NULL
--   AND EXISTS (SELECT 1 FROM CODE_ACCES_PARTICIPANT a WHERE a.ID_PARTICIPANT = p.ID_PARTICIPANT);
-- COMMIT;
-- DROP TABLE CODE_ACCES_PARTICIPANT;   -- une fois la migration verifiee

-- 2c) Date et heure de la derniere entree acceptee par la porte (mise a jour a chaque code valide)
--     (ORA-01430 : la colonne existe deja -> ignorer)
ALTER TABLE PARTICIPANT ADD (DATE_ENTREE TIMESTAMP(0));
--     Si la colonne existe deja en DATE (heure non affichee) : la convertir
-- ALTER TABLE PARTICIPANT MODIFY (DATE_ENTREE TIMESTAMP(0));

-- 3) Journal de la porte : chaque code tape (autorise ou refuse)
CREATE SEQUENCE SEQ_JOURNAL_PORTE START WITH 1 INCREMENT BY 1 NOCACHE;

CREATE TABLE JOURNAL_PORTE (
    ID_ENTREE      NUMBER PRIMARY KEY,
    ID_PARTICIPANT NUMBER,
    CODE_SAISI     VARCHAR2(20),
    RESULTAT       VARCHAR2(30) NOT NULL,   -- AUTORISE, CODE_INCONNU, CODE_INVALIDE, COMPETITION_CLOSE
    DATE_ENTREE    DATE DEFAULT SYSDATE NOT NULL,
    CONSTRAINT FK_JOURNAL_PORTE_PART FOREIGN KEY (ID_PARTICIPANT)
        REFERENCES PARTICIPANT (ID_PARTICIPANT) ON DELETE SET NULL
);

-- 4) Donner un code unique a chaque participant qui n'en a pas encore
DECLARE
    v_code VARCHAR2(6);
BEGIN
    FOR p IN (SELECT ID_PARTICIPANT FROM PARTICIPANT WHERE CODE_ACCES IS NULL) LOOP
        LOOP
            v_code := TO_CHAR(TRUNC(DBMS_RANDOM.VALUE(100000, 1000000)));
            BEGIN
                UPDATE PARTICIPANT SET CODE_ACCES = v_code WHERE ID_PARTICIPANT = p.ID_PARTICIPANT;
                EXIT;
            EXCEPTION WHEN DUP_VAL_ON_INDEX THEN NULL;   -- code deja pris : on en tire un autre
            END;
        END LOOP;
    END LOOP;
    COMMIT;
END;
/

-- Verifications
SELECT p.ID_PARTICIPANT, p.PRENOM, p.NOM, e.NOM_EQUIPE, p.CODE_ACCES
FROM PARTICIPANT p
LEFT JOIN EQUIPE e ON e.ID_EQUIPE = p.ID_EQUIPE
ORDER BY e.NOM_EQUIPE, p.NOM;

-- SELECT j.DATE_ENTREE, p.PRENOM, p.NOM, j.CODE_SAISI, j.RESULTAT
-- FROM JOURNAL_PORTE j LEFT JOIN PARTICIPANT p ON p.ID_PARTICIPANT = j.ID_PARTICIPANT
-- ORDER BY j.DATE_ENTREE DESC;

-- Voir la date/heure d'entree des participants (TO_CHAR pour afficher l'heure dans SQL Developer)
-- SELECT PRENOM, NOM, CODE_ACCES, TO_CHAR(DATE_ENTREE, 'DD/MM/YYYY HH24:MI:SS') AS DATE_ENTREE
-- FROM PARTICIPANT ORDER BY DATE_ENTREE DESC NULLS LAST;
