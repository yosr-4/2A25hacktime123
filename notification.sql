-- =====================================================================
--  HackTime - journal des notifications du module Employés
--    Notification (id_notification, date_notif, module, action,
--                  message, auteur, lu)
--  Chaque modification faite dans la gestion des employés y est
--  enregistrée, puis affichée dans la cloche de l'application.
--  À exécuter une seule fois (SQL Developer, connecté en hackathon, F5).
-- =====================================================================

CREATE TABLE NOTIFICATION (
    ID_NOTIFICATION  NUMBER         CONSTRAINT PK_NOTIFICATION PRIMARY KEY,
    DATE_NOTIF       DATE           DEFAULT SYSDATE NOT NULL,
    MODULE           VARCHAR2(20)   DEFAULT 'EMPLOYES' NOT NULL,
    ACTION           VARCHAR2(20)   NOT NULL
                     CONSTRAINT CK_NOTIFICATION_ACTION CHECK (ACTION IN
                     ('AJOUT', 'MODIFICATION', 'SUPPRESSION', 'AFFECTATION', 'MOT_DE_PASSE', 'POINTAGE')),
    MESSAGE          VARCHAR2(300)  NOT NULL,
    AUTEUR           VARCHAR2(30),
    LU               NUMBER(1)      DEFAULT 0 NOT NULL
                     CONSTRAINT CK_NOTIFICATION_LU CHECK (LU IN (0, 1))
);

CREATE SEQUENCE SEQ_NOTIFICATION START WITH 1 INCREMENT BY 1 NOCACHE;

CREATE OR REPLACE TRIGGER TRG_NOTIFICATION_ID
BEFORE INSERT ON NOTIFICATION FOR EACH ROW
BEGIN
    IF :NEW.ID_NOTIFICATION IS NULL THEN
        SELECT SEQ_NOTIFICATION.NEXTVAL INTO :NEW.ID_NOTIFICATION FROM DUAL;
    END IF;
END;
/

COMMIT;

-- Vérification :
-- SELECT * FROM NOTIFICATION ORDER BY DATE_NOTIF DESC;
