-- =====================================================================
--  HackTime - Planning DÉTAILLÉ des compétitions (onglet « Planning » + borne LCD)
--    Planning (id_planning, #id_competition, jour, heure_debut, heure_fin,
--              activite, salle, type_activite, animateur)
--    -> plusieurs étapes par jour : accueil, icebreaker, work, pause café, déjeuner,
--       workshop, formation, pitch, remise des prix...
--  SQL Developer : connexion hackathon -> Fichier > Ouvrir ce fichier -> F5
--  On peut le lancer plusieurs fois. Les étapes déjà saisies sont gardées.
--  (à lancer APRÈS planning_competition.sql)
-- =====================================================================
SET SERVEROUTPUT ON

DECLARE
    n NUMBER;
BEGIN
    -- 1. table PLANNING (si planning_competition.sql n'a jamais été lancé)
    SELECT COUNT(*) INTO n FROM user_tables WHERE table_name = 'PLANNING';
    IF n = 0 THEN
        EXECUTE IMMEDIATE 'CREATE TABLE PLANNING (
            ID_PLANNING    NUMBER       CONSTRAINT PK_PLANNING PRIMARY KEY,
            ID_COMPETITION NUMBER       NOT NULL
                           CONSTRAINT FK_PLANNING_COMPETITION REFERENCES COMPETITION (ID_COMPETITION)
                           ON DELETE CASCADE,
            JOUR           NUMBER(2)    DEFAULT 1 NOT NULL CONSTRAINT CK_PLANNING_JOUR CHECK (JOUR >= 1),
            HEURE_DEBUT    VARCHAR2(5)  NOT NULL,
            HEURE_FIN      VARCHAR2(5)  NOT NULL,
            ACTIVITE       VARCHAR2(30) NOT NULL,
            SALLE          VARCHAR2(20) NOT NULL,
            CONSTRAINT CK_PLANNING_HEURES CHECK (HEURE_FIN > HEURE_DEBUT))';
        DBMS_OUTPUT.PUT_LINE('1. Table PLANNING creee.');
    ELSE
        DBMS_OUTPUT.PUT_LINE('1. Table PLANNING : deja faite.');
    END IF;

    -- 2. plusieurs étapes par jour : on enlève la contrainte « une seule ligne par jour »
    SELECT COUNT(*) INTO n FROM user_constraints WHERE constraint_name = 'UQ_PLANNING_JOUR';
    IF n > 0 THEN
        EXECUTE IMMEDIATE 'ALTER TABLE PLANNING DROP CONSTRAINT UQ_PLANNING_JOUR';
        DBMS_OUTPUT.PUT_LINE('2. Contrainte UQ_PLANNING_JOUR supprimee (plusieurs etapes par jour).');
    END IF;

    -- 3. salle plus longue (ex. SALLE D'EXPO)
    SELECT COUNT(*) INTO n FROM user_tab_columns
     WHERE table_name = 'PLANNING' AND column_name = 'SALLE' AND data_length < 20;
    IF n > 0 THEN
        EXECUTE IMMEDIATE 'ALTER TABLE PLANNING MODIFY (SALLE VARCHAR2(20))';
        DBMS_OUTPUT.PUT_LINE('3. Colonne SALLE agrandie (20 caracteres).');
    END IF;

    -- 4. type de l'activité (pour les couleurs et la borne) + animateur
    SELECT COUNT(*) INTO n FROM user_tab_columns WHERE table_name = 'PLANNING' AND column_name = 'TYPE_ACTIVITE';
    IF n = 0 THEN
        EXECUTE IMMEDIATE 'ALTER TABLE PLANNING ADD (TYPE_ACTIVITE VARCHAR2(20) DEFAULT ''TRAVAIL'' NOT NULL)';
        EXECUTE IMMEDIATE 'ALTER TABLE PLANNING ADD CONSTRAINT CK_PLANNING_TYPE CHECK (TYPE_ACTIVITE IN
                           (''TRAVAIL'', ''ATELIER'', ''FORMATION'', ''PAUSE'', ''REPAS'', ''CEREMONIE''))';
        DBMS_OUTPUT.PUT_LINE('4. Colonne TYPE_ACTIVITE ajoutee.');
    END IF;
    SELECT COUNT(*) INTO n FROM user_tab_columns WHERE table_name = 'PLANNING' AND column_name = 'ANIMATEUR';
    IF n = 0 THEN
        EXECUTE IMMEDIATE 'ALTER TABLE PLANNING ADD (ANIMATEUR VARCHAR2(60))';
        DBMS_OUTPUT.PUT_LINE('   Colonne ANIMATEUR ajoutee.');
    END IF;

    -- 5. types des anciennes lignes, devinés d'après l'activité
    EXECUTE IMMEDIATE q'[UPDATE PLANNING SET TYPE_ACTIVITE = CASE
            WHEN ACTIVITE LIKE 'PAUSE%' THEN 'PAUSE'
            WHEN ACTIVITE IN ('DEJEUNER', 'DINER', 'REPAS') THEN 'REPAS'
            WHEN ACTIVITE IN ('ATELIERS', 'WORKSHOP', 'ICEBREAKER', 'MENTORAT') THEN 'ATELIER'
            WHEN ACTIVITE LIKE 'FORMATION%' THEN 'FORMATION'
            WHEN ACTIVITE IN ('LANCEMENT', 'OUVERTURE', 'ACCUEIL', 'PITCH', 'JURY', 'DELIBERATION',
                              'REMISE PRIX', 'REMISE DES PRIX') THEN 'CEREMONIE'
            ELSE 'TRAVAIL' END
          WHERE TYPE_ACTIVITE = 'TRAVAIL']';
    DBMS_OUTPUT.PUT_LINE('5. Types des etapes existantes mis a jour (' || SQL%ROWCOUNT || ' lignes).');

    -- 6. la salle de chaque compétition (le planning l'utilise pour toutes ses activités)
    SELECT COUNT(*) INTO n FROM user_tab_columns WHERE table_name = 'COMPETITION' AND column_name = 'SALLE';
    IF n = 0 THEN
        EXECUTE IMMEDIATE 'ALTER TABLE COMPETITION ADD (SALLE VARCHAR2(30))';
        DBMS_OUTPUT.PUT_LINE('6. Colonne COMPETITION.SALLE ajoutee.');
    END IF;

    -- 7. recherche rapide du planning d'une compétition
    SELECT COUNT(*) INTO n FROM user_indexes WHERE index_name = 'IX_PLANNING_COMP_JOUR';
    IF n = 0 THEN
        EXECUTE IMMEDIATE 'CREATE INDEX IX_PLANNING_COMP_JOUR ON PLANNING (ID_COMPETITION, JOUR, HEURE_DEBUT)';
        DBMS_OUTPUT.PUT_LINE('7. Index IX_PLANNING_COMP_JOUR cree.');
    END IF;
    COMMIT;
END;
/

-- Vérification :
-- SELECT C.NOM, P.JOUR, P.HEURE_DEBUT, P.HEURE_FIN, P.ACTIVITE, P.SALLE, P.TYPE_ACTIVITE, P.ANIMATEUR
-- FROM PLANNING P JOIN COMPETITION C ON C.ID_COMPETITION = P.ID_COMPETITION
-- ORDER BY C.NOM, P.JOUR, P.HEURE_DEBUT;
