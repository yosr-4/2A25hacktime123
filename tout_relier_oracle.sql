-- =====================================================================
--  HackTime - TOUTES les modifications de la base, en un seul script
--  SQL Developer : connexion hackathon -> Fichier > Ouvrir ce fichier -> F5
--  Chaque partie verifie d'abord si elle est deja faite :
--  on peut le lancer plusieurs fois, les donnees sont conservees.
-- =====================================================================
SET SERVEROUTPUT ON

DECLARE
    n NUMBER;

    -- compte de connexion : cree s'il n'existe pas, sinon mot de passe et acces mis a jour
    PROCEDURE compte(p_login VARCHAR2, p_nom VARCHAR2, p_role VARCHAR2, p_acces VARCHAR2) IS
        v_existe NUMBER;
        v_id     NUMBER;
    BEGIN
        SELECT COUNT(*) INTO v_existe FROM EMPLOYE WHERE LOWER(LOGIN) = LOWER(p_login);
        IF v_existe > 0 THEN
            EXECUTE IMMEDIATE 'UPDATE EMPLOYE SET LOGIN = :1, MDP = :2, ACCES = :3 WHERE LOWER(LOGIN) = LOWER(:4)'
                USING p_login, p_login, p_acces, p_login;
            DBMS_OUTPUT.PUT_LINE('   compte ' || p_login || ' mis a jour -> ' || p_acces);
        ELSE
            SELECT NVL(MAX(ID_EMPLOYE), 0) + 1 INTO v_id FROM EMPLOYE;
            EXECUTE IMMEDIATE 'INSERT INTO EMPLOYE (ID_EMPLOYE, NOM, PRENOM, EMAIL, ROLE, LOGIN, MDP, ACCES)
                               VALUES (:1, :2, :3, :4, :5, :6, :7, :8)'
                USING v_id, p_nom, p_nom, p_login || '@hacktime.tn', p_role, p_login, p_login, p_acces;
            DBMS_OUTPUT.PUT_LINE('   compte ' || p_login || ' cree -> ' || p_acces);
        END IF;
    END;
BEGIN
    -- ------------------------------------------------------------------
    -- 1. Nom de competition unique
    -- ------------------------------------------------------------------
    SELECT COUNT(*) INTO n FROM user_constraints WHERE constraint_name = 'UQ_COMPETITION_NOM';
    IF n = 0 THEN
        SELECT COUNT(*) INTO n FROM (SELECT NOM FROM COMPETITION GROUP BY NOM HAVING COUNT(*) > 1);
        IF n > 0 THEN
            DBMS_OUTPUT.PUT_LINE('1. ATTENTION : noms de competition en double, corrigez-les puis relancez.');
        ELSE
            EXECUTE IMMEDIATE 'ALTER TABLE COMPETITION ADD CONSTRAINT UQ_COMPETITION_NOM UNIQUE (NOM)';
            DBMS_OUTPUT.PUT_LINE('1. Nom de competition rendu unique.');
        END IF;
    ELSE
        DBMS_OUTPUT.PUT_LINE('1. Nom unique : deja fait.');
    END IF;

    -- ------------------------------------------------------------------
    -- 2. Jury d'une competition : COMPETITION.ID_JURY -> EMPLOYE
    -- ------------------------------------------------------------------
    SELECT COUNT(*) INTO n FROM user_tab_columns WHERE table_name = 'COMPETITION' AND column_name = 'ID_JURY';
    IF n = 0 THEN
        EXECUTE IMMEDIATE 'ALTER TABLE COMPETITION ADD (ID_JURY NUMBER)';
        DBMS_OUTPUT.PUT_LINE('2. Colonne COMPETITION.ID_JURY ajoutee.');
    ELSE
        DBMS_OUTPUT.PUT_LINE('2. Colonne ID_JURY : deja faite.');
    END IF;
    SELECT COUNT(*) INTO n FROM user_constraints WHERE constraint_name = 'FK_COMPETITION_JURY';
    IF n = 0 THEN
        EXECUTE IMMEDIATE 'ALTER TABLE COMPETITION ADD CONSTRAINT FK_COMPETITION_JURY
                           FOREIGN KEY (ID_JURY) REFERENCES EMPLOYE (ID_EMPLOYE) ON DELETE SET NULL';
        DBMS_OUTPUT.PUT_LINE('   cle FK_COMPETITION_JURY ajoutee.');
    END IF;
    EXECUTE IMMEDIATE q'[
        CREATE OR REPLACE TRIGGER TRG_COMPETITION_JURY
        BEFORE INSERT OR UPDATE OF ID_JURY ON COMPETITION
        FOR EACH ROW
        WHEN (NEW.ID_JURY IS NOT NULL)
        DECLARE
            v_role EMPLOYE.ROLE%TYPE;
        BEGIN
            SELECT ROLE INTO v_role FROM EMPLOYE WHERE ID_EMPLOYE = :NEW.ID_JURY;
            IF v_role <> 'JURY' THEN
                RAISE_APPLICATION_ERROR(-20001, 'Cet employe n''est pas un jury.');
            END IF;
        END;]';

    -- ------------------------------------------------------------------
    -- 3. Acces par gestion : EMPLOYE.ACCES + comptes de connexion
    -- ------------------------------------------------------------------
    SELECT COUNT(*) INTO n FROM user_tab_columns WHERE table_name = 'EMPLOYE' AND column_name = 'ACCES';
    IF n = 0 THEN
        EXECUTE IMMEDIATE 'ALTER TABLE EMPLOYE ADD (ACCES VARCHAR2(20))';
        EXECUTE IMMEDIATE 'ALTER TABLE EMPLOYE ADD CONSTRAINT CK_EMPLOYE_ACCES CHECK (ACCES IN '
            || '(''TOUT'', ''COMPETITIONS'', ''EQUIPES'', ''PARTICIPANTS'', ''ATELIERS'', ''EMPLOYES''))';
        DBMS_OUTPUT.PUT_LINE('3. Colonne EMPLOYE.ACCES ajoutee.');
    ELSE
        DBMS_OUTPUT.PUT_LINE('3. Colonne ACCES : deja faite.');
    END IF;
    compte('hacktime123', 'Admin',   'ADMINISTRATEUR', 'TOUT');
    compte('yosr123',     'Yosr',    'ORGANISATEUR',   'COMPETITIONS');
    compte('mariem123',   'Mariem',  'ORGANISATEUR',   'EQUIPES');
    compte('yasmine123',  'Yasmine', 'ORGANISATEUR',   'PARTICIPANTS');
    compte('adam123',     'Adam',    'ORGANISATEUR',   'ATELIERS');
    compte('mohamed123',  'Mohamed', 'ORGANISATEUR',   'EMPLOYES');

    -- ------------------------------------------------------------------
    -- 4. Sequences recalees apres le plus grand ID (evite l'erreur ORA-00001)
    -- ------------------------------------------------------------------
    FOR s IN (SELECT 'SEQ_COMPETITION' seq, 'COMPETITION' tab, 'ID_COMPETITION' col FROM DUAL UNION ALL
              SELECT 'SEQ_EMPLOYE', 'EMPLOYE', 'ID_EMPLOYE' FROM DUAL UNION ALL
              SELECT 'SEQ_ATELIER', 'ATELIER', 'ID_ATELIER' FROM DUAL UNION ALL
              SELECT 'SEQ_EQUIPE', 'EQUIPE', 'ID_EQUIPE' FROM DUAL UNION ALL
              SELECT 'SEQ_PARTICIPANT', 'PARTICIPANT', 'ID_PARTICIPANT' FROM DUAL) LOOP
        SELECT COUNT(*) INTO n FROM user_sequences WHERE sequence_name = s.seq;
        IF n > 0 THEN
            EXECUTE IMMEDIATE 'SELECT NVL(MAX(' || s.col || '), 0) + 1 FROM ' || s.tab INTO n;
            EXECUTE IMMEDIATE 'DROP SEQUENCE ' || s.seq;
            EXECUTE IMMEDIATE 'CREATE SEQUENCE ' || s.seq || ' START WITH ' || n || ' INCREMENT BY 1 NOCACHE';
        END IF;
    END LOOP;
    DBMS_OUTPUT.PUT_LINE('4. Sequences recalees.');

    -- ------------------------------------------------------------------
    -- 5. Gestion des competitions : GERER (Employe n,n Competition)
    --    les anciens responsables (COMPETITION.ID_EMPLOYE) sont recopies
    -- ------------------------------------------------------------------
    SELECT COUNT(*) INTO n FROM user_tables WHERE table_name = 'GERER';
    IF n = 0 THEN
        EXECUTE IMMEDIATE 'CREATE TABLE GERER (
            ID_EMPLOYE     NUMBER NOT NULL
                           CONSTRAINT FK_GERER_EMPLOYE REFERENCES EMPLOYE (ID_EMPLOYE) ON DELETE CASCADE,
            ID_COMPETITION NUMBER NOT NULL
                           CONSTRAINT FK_GERER_COMPETITION REFERENCES COMPETITION (ID_COMPETITION) ON DELETE CASCADE,
            CONSTRAINT PK_GERER PRIMARY KEY (ID_EMPLOYE, ID_COMPETITION))';
        DBMS_OUTPUT.PUT_LINE('5. Table GERER creee.');
    ELSE
        DBMS_OUTPUT.PUT_LINE('5. Table GERER : deja faite.');
    END IF;
    SELECT COUNT(*) INTO n FROM user_tab_columns WHERE table_name = 'COMPETITION' AND column_name = 'ID_EMPLOYE';
    IF n > 0 THEN
        EXECUTE IMMEDIATE 'INSERT INTO GERER (ID_EMPLOYE, ID_COMPETITION)
                           SELECT C.ID_EMPLOYE, C.ID_COMPETITION FROM COMPETITION C
                           WHERE C.ID_EMPLOYE IS NOT NULL AND NOT EXISTS
                                 (SELECT 1 FROM GERER G WHERE G.ID_EMPLOYE = C.ID_EMPLOYE
                                                          AND G.ID_COMPETITION = C.ID_COMPETITION)';
        EXECUTE IMMEDIATE 'ALTER TABLE COMPETITION DROP COLUMN ID_EMPLOYE';
        DBMS_OUTPUT.PUT_LINE('   responsables recopies dans GERER, colonne COMPETITION.ID_EMPLOYE retiree.');
    END IF;

    -- ------------------------------------------------------------------
    -- 6. Notifications du module Employes : NOTIFICATION
    -- ------------------------------------------------------------------
    SELECT COUNT(*) INTO n FROM user_tables WHERE table_name = 'NOTIFICATION';
    IF n = 0 THEN
        EXECUTE IMMEDIATE 'CREATE TABLE NOTIFICATION (
            ID_NOTIFICATION NUMBER        CONSTRAINT PK_NOTIFICATION PRIMARY KEY,
            DATE_NOTIF      DATE          DEFAULT SYSDATE NOT NULL,
            MODULE          VARCHAR2(20)  DEFAULT ''EMPLOYES'' NOT NULL,
            ACTION          VARCHAR2(20)  NOT NULL
                            CONSTRAINT CK_NOTIFICATION_ACTION CHECK (ACTION IN
                            (''AJOUT'', ''MODIFICATION'', ''SUPPRESSION'', ''AFFECTATION'', ''MOT_DE_PASSE'')),
            MESSAGE         VARCHAR2(300) NOT NULL,
            AUTEUR          VARCHAR2(30),
            LU              NUMBER(1)     DEFAULT 0 NOT NULL
                            CONSTRAINT CK_NOTIFICATION_LU CHECK (LU IN (0, 1)))';
        DBMS_OUTPUT.PUT_LINE('6. Table NOTIFICATION creee.');
    ELSE
        DBMS_OUTPUT.PUT_LINE('6. Table NOTIFICATION : deja faite.');
    END IF;
    SELECT COUNT(*) INTO n FROM user_sequences WHERE sequence_name = 'SEQ_NOTIFICATION';
    IF n = 0 THEN
        EXECUTE IMMEDIATE 'SELECT NVL(MAX(ID_NOTIFICATION), 0) + 1 FROM NOTIFICATION' INTO n;
        EXECUTE IMMEDIATE 'CREATE SEQUENCE SEQ_NOTIFICATION START WITH ' || n || ' INCREMENT BY 1 NOCACHE';
    END IF;
    EXECUTE IMMEDIATE q'[
        CREATE OR REPLACE TRIGGER TRG_NOTIFICATION_ID
        BEFORE INSERT ON NOTIFICATION FOR EACH ROW
        BEGIN
            IF :NEW.ID_NOTIFICATION IS NULL THEN
                SELECT SEQ_NOTIFICATION.NEXTVAL INTO :NEW.ID_NOTIFICATION FROM DUAL;
            END IF;
        END;]';

    -- ------------------------------------------------------------------
    -- 7. Triggers recompiles (les sequences recreees a l'etape 4 les rendent INVALID)
    -- ------------------------------------------------------------------
    FOR t IN (SELECT object_name FROM user_objects WHERE object_type = 'TRIGGER' AND status = 'INVALID') LOOP
        EXECUTE IMMEDIATE 'ALTER TRIGGER ' || t.object_name || ' COMPILE';
    END LOOP;
    DBMS_OUTPUT.PUT_LINE('7. Triggers recompiles.');

    -- ------------------------------------------------------------------
    -- 8. Gestion des equipes : chef d'equipe, ville et position (equipes.cpp)
    -- ------------------------------------------------------------------
    FOR col IN (SELECT 'ID_CHEF' nom, 'NUMBER' typ FROM DUAL
                UNION ALL SELECT 'VILLE', 'VARCHAR2(60)' FROM DUAL
                UNION ALL SELECT 'LATITUDE', 'NUMBER(9,6)' FROM DUAL
                UNION ALL SELECT 'LONGITUDE', 'NUMBER(9,6)' FROM DUAL) LOOP
        SELECT COUNT(*) INTO n FROM user_tab_columns WHERE table_name = 'EQUIPE' AND column_name = col.nom;
        IF n = 0 THEN
            EXECUTE IMMEDIATE 'ALTER TABLE EQUIPE ADD (' || col.nom || ' ' || col.typ || ')';
            DBMS_OUTPUT.PUT_LINE('8. Colonne EQUIPE.' || col.nom || ' ajoutee.');
        END IF;
    END LOOP;
    SELECT COUNT(*) INTO n FROM user_constraints WHERE constraint_name = 'FK_EQUIPE_CHEF';
    IF n = 0 THEN
        EXECUTE IMMEDIATE 'ALTER TABLE EQUIPE ADD CONSTRAINT FK_EQUIPE_CHEF FOREIGN KEY (ID_CHEF) '
                       || 'REFERENCES PARTICIPANT (ID_PARTICIPANT) ON DELETE SET NULL';
        DBMS_OUTPUT.PUT_LINE('8. Cle FK_EQUIPE_CHEF ajoutee.');
    END IF;
    DBMS_OUTPUT.PUT_LINE('8. Colonnes de EQUIPE : ok.');

    -- ------------------------------------------------------------------
    -- 9. Gestion des employes : pointage par badge RFID (scenario Arduino)
    --    EMPLOYE.BADGE = UID du badge (unique) ; POINTAGE = debut/fin de service
    -- ------------------------------------------------------------------
    SELECT COUNT(*) INTO n FROM user_tab_columns WHERE table_name = 'EMPLOYE' AND column_name = 'BADGE';
    IF n = 0 THEN
        EXECUTE IMMEDIATE 'ALTER TABLE EMPLOYE ADD (BADGE VARCHAR2(30) CONSTRAINT UQ_EMPLOYE_BADGE UNIQUE)';
        DBMS_OUTPUT.PUT_LINE('9. Colonne EMPLOYE.BADGE ajoutee.');
    END IF;
    SELECT COUNT(*) INTO n FROM user_tables WHERE table_name = 'POINTAGE';
    IF n = 0 THEN
        EXECUTE IMMEDIATE 'CREATE TABLE POINTAGE (
            ID_POINTAGE NUMBER CONSTRAINT PK_POINTAGE PRIMARY KEY,
            ID_EMPLOYE  NUMBER NOT NULL
                        CONSTRAINT FK_POINTAGE_EMPLOYE REFERENCES EMPLOYE (ID_EMPLOYE) ON DELETE CASCADE,
            DEBUT       DATE   NOT NULL,
            FIN         DATE,
            CONSTRAINT CK_POINTAGE_FIN CHECK (FIN IS NULL OR FIN >= DEBUT))';
        DBMS_OUTPUT.PUT_LINE('9. Table POINTAGE creee.');
    END IF;
    -- les notifications acceptent l'action POINTAGE
    --    (contrainte recreee a chaque fois : Oracle 11g ne permet pas de lire son texte avec LIKE)
    SELECT COUNT(*) INTO n FROM user_constraints WHERE constraint_name = 'CK_NOTIFICATION_ACTION';
    IF n > 0 THEN
        EXECUTE IMMEDIATE 'ALTER TABLE NOTIFICATION DROP CONSTRAINT CK_NOTIFICATION_ACTION';
    END IF;
    EXECUTE IMMEDIATE 'ALTER TABLE NOTIFICATION ADD CONSTRAINT CK_NOTIFICATION_ACTION CHECK (ACTION IN '
                   || '(''AJOUT'', ''MODIFICATION'', ''SUPPRESSION'', ''AFFECTATION'', ''MOT_DE_PASSE'', ''POINTAGE''))';
    DBMS_OUTPUT.PUT_LINE('9. Pointage par badge : ok.');
END;
/

COMMIT;

-- =====================================================================
-- Verification (Ctrl+Entree sur chaque ligne) :
-- SELECT LOGIN, MDP, ROLE, ACCES FROM EMPLOYE ORDER BY ID_EMPLOYE;
-- DESC COMPETITION;            -> ID_JURY
-- SELECT constraint_name, constraint_type FROM user_constraints WHERE table_name = 'COMPETITION';
-- SELECT * FROM GERER;                                       -> responsables des competitions
-- SELECT * FROM NOTIFICATION ORDER BY DATE_NOTIF DESC;       -> journal du module Employes
-- =====================================================================
