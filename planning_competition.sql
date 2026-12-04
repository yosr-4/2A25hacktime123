-- =====================================================================
--  HackTime - Scénario Arduino : planning de chaque jour des compétitions
--    Planning (id_planning, #id_competition, jour, heure_debut, heure_fin,
--              activite, salle)            -> UNE ligne par jour
--  La borne Arduino affiche le nom de la compétition en cours et, toutes les
--  5 secondes, le planning d'un jour (Qt fait le SELECT et envoie au LCD).
--  SQL Developer : connexion hackathon -> Fichier > Ouvrir ce fichier -> F5
--  On peut le lancer plusieurs fois : les données déjà saisies sont gardées.
-- =====================================================================
SET SERVEROUTPUT ON

DECLARE
    n       NUMBER;
    cur     SYS_REFCURSOR;
    v_id    NUMBER;
    v_debut DATE;
    v_fin   DATE;
    v_jours NUMBER;
    v_total NUMBER := 0;

    -- ajoute le planning d'un jour (ID = plus grand ID + 1)
    PROCEDURE jour(p_comp NUMBER, p_jour NUMBER, p_hd VARCHAR2, p_hf VARCHAR2,
                   p_act VARCHAR2, p_salle VARCHAR2) IS
    BEGIN
        EXECUTE IMMEDIATE
            'INSERT INTO PLANNING (ID_PLANNING, ID_COMPETITION, JOUR, HEURE_DEBUT, HEURE_FIN, ACTIVITE, SALLE)
             SELECT NVL(MAX(ID_PLANNING), 0) + 1, :1, :2, :3, :4, :5, :6 FROM PLANNING'
            USING p_comp, p_jour, p_hd, p_hf, p_act, p_salle;
    END;
BEGIN
    -- 1. table PLANNING (liée à COMPETITION, supprimée avec elle)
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
            SALLE          VARCHAR2(10) NOT NULL,
            CONSTRAINT CK_PLANNING_HEURES CHECK (HEURE_FIN > HEURE_DEBUT))';
        DBMS_OUTPUT.PUT_LINE('1. Table PLANNING creee.');
    ELSE
        DBMS_OUTPUT.PUT_LINE('1. Table PLANNING : deja faite.');
        -- ancienne version (plusieurs lignes pour un même jour) : planning refait
        EXECUTE IMMEDIATE 'DELETE FROM PLANNING WHERE ID_COMPETITION IN
                           (SELECT ID_COMPETITION FROM PLANNING GROUP BY ID_COMPETITION, JOUR HAVING COUNT(*) > 1)';
        IF SQL%ROWCOUNT > 0 THEN
            DBMS_OUTPUT.PUT_LINE('   ancien planning detaille supprime (' || SQL%ROWCOUNT || ' lignes).');
        END IF;
    END IF;

    -- 2. un seul planning par jour et par compétition
    SELECT COUNT(*) INTO n FROM user_constraints WHERE constraint_name = 'UQ_PLANNING_JOUR';
    IF n = 0 THEN
        EXECUTE IMMEDIATE 'ALTER TABLE PLANNING ADD CONSTRAINT UQ_PLANNING_JOUR UNIQUE (ID_COMPETITION, JOUR)';
        DBMS_OUTPUT.PUT_LINE('2. Contrainte UQ_PLANNING_JOUR ajoutee.');
    END IF;

    -- 3. planning type (une ligne par jour) pour chaque compétition qui n'en a pas
    --    tous les jours : CODING dans la salle B1..B9, 9h-17h
    --    dernier jour (compétition de plusieurs jours) : PITCH à l'AMPHI 3, 10h-18h
    OPEN cur FOR 'SELECT C.ID_COMPETITION, C.DATE_DEBUT, C.DATE_FIN FROM COMPETITION C
                  WHERE NOT EXISTS (SELECT 1 FROM PLANNING P WHERE P.ID_COMPETITION = C.ID_COMPETITION)
                  ORDER BY C.ID_COMPETITION';
    LOOP
        FETCH cur INTO v_id, v_debut, v_fin;
        EXIT WHEN cur%NOTFOUND;
        v_jours := GREATEST(TRUNC(v_fin) - TRUNC(v_debut) + 1, 1);
        FOR j IN 1 .. v_jours LOOP
            IF j = v_jours AND v_jours > 1 THEN
                jour(v_id, j, '10:00', '18:00', 'PITCH', 'AMPHI 3');
            ELSE
                jour(v_id, j, '09:00', '17:00', 'CODING', 'B' || TO_CHAR(1 + MOD(v_id, 9)));
            END IF;
        END LOOP;
        v_total := v_total + 1;
    END LOOP;
    CLOSE cur;
    DBMS_OUTPUT.PUT_LINE('3. Planning cree pour ' || v_total || ' competition(s).');
    COMMIT;
END;
/

-- Vérification :
-- SELECT C.NOM, P.JOUR, P.ACTIVITE, P.SALLE, P.HEURE_DEBUT, P.HEURE_FIN
-- FROM PLANNING P JOIN COMPETITION C ON C.ID_COMPETITION = P.ID_COMPETITION
-- ORDER BY C.NOM, P.JOUR;
--
-- Exemple : changer le planning du jour 2 d'une compétition
-- UPDATE PLANNING SET ACTIVITE = 'HALL', SALLE = 'AMPHI 3', HEURE_DEBUT = '10:00', HEURE_FIN = '18:00'
-- WHERE JOUR = 2 AND ID_COMPETITION = (SELECT ID_COMPETITION FROM COMPETITION WHERE NOM = 'HealthTech Innovation');
-- COMMIT;
