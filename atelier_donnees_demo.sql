-- =====================================================================
--  HackTime - ateliers de démonstration pour tester l'assistant IA
--  SQL Developer : connexion hackathon -> ouvrir ce fichier -> F5
--  - rattache les ateliers à la 1re compétition existante
--  - dates RELATIVES à aujourd'hui (le test marche quelle que soit la date)
--  - contient volontairement UN conflit de salle (Salle 204) pour tester la détection
--  - peut être relancé : un atelier déjà présent (même titre) n'est pas recréé
--  Hypothèses : DUREE en minutes, DATE_ATELIER de type DATE.
-- =====================================================================
SET SERVEROUTPUT ON

DECLARE
    v_comp NUMBER;

    PROCEDURE atelier(p_titre VARCHAR2, p_desc VARCHAR2, p_jours NUMBER, p_heure NUMBER,
                      p_duree NUMBER, p_salle VARCHAR2, p_cap NUMBER) IS
        v_id NUMBER;
        n    NUMBER;
    BEGIN
        SELECT COUNT(*) INTO n FROM ATELIER WHERE TITRE = p_titre;
        IF n > 0 THEN
            DBMS_OUTPUT.PUT_LINE('   deja present : ' || p_titre);
            RETURN;
        END IF;
        SELECT NVL(MAX(ID_ATELIER), 0) + 1 INTO v_id FROM ATELIER;
        INSERT INTO ATELIER (ID_ATELIER, TITRE, DESCRIPTION, DATE_ATELIER, DUREE, SALLE, CAPACITE, ID_COMPETITION)
        VALUES (v_id, p_titre, p_desc, TRUNC(SYSDATE) + p_jours + p_heure / 24, p_duree, p_salle, p_cap, v_comp);
        DBMS_OUTPUT.PUT_LINE('   ajoute : ' || p_titre);
    END;
BEGIN
    SELECT MIN(ID_COMPETITION) INTO v_comp FROM COMPETITION;
    IF v_comp IS NULL THEN
        RAISE_APPLICATION_ERROR(-20010, 'Creez d''abord une competition (module Competitions).');
    END IF;

    --      titre                         description                                  +jours heure duree salle        capacite
    atelier('Workshop IA et ML',          'Initiation au machine learning.',            1,    10,   120,  'Salle 204',  30);
    atelier('Git et collaboration',       'Bonnes pratiques de travail en equipe.',     1,    14,    90,  'Salle 101',  40);
    atelier('Pitch en 3 minutes',         'Presenter son projet devant le jury.',       3,     9.5,  60,  'Salle 204',  25);
    atelier('Atelier UX rapide',          'Maquetter une interface en une heure.',      3,    10,    60,  'Salle 204',  20);   -- CONFLIT avec le Pitch
    atelier('Capteurs et IoT',            'Prototypage rapide avec Arduino.',           5,    15,   180,  'Labo 1',     20);
    atelier('Cybersecurite pour debutants','Les bases de la securite informatique.',   -10,    10,   120,  'Salle 305',  35);
    COMMIT;
END;
/

-- Verification :
-- SELECT ID_ATELIER, TITRE, DATE_ATELIER, DUREE, SALLE, CAPACITE, ID_COMPETITION FROM ATELIER ORDER BY DATE_ATELIER;
