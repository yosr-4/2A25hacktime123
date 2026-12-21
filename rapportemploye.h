#ifndef RAPPORTEMPLOYE_H
#define RAPPORTEMPLOYE_H

#include "employe.h"
#include "notification.h"

#include <QList>
#include <QMap>
#include <QPair>
#include <QString>

// Module Employés : exports de la liste affichée
//  - PDF  : contrat de travail d'un employé (parties, articles, signatures,
//           annexe : compétitions et historique) : uniquement ses données ;
//  - Excel : classeur .xlsx à 3 feuilles (Employés, Statistiques, Compétitions).
class RapportEmploye
{
public:
    RapportEmploye(const QList<Employe> &selection, const QList<Employe> &tous,
                   const QList<CompetitionGeree> &competitions, const QString &auteur,
                   const QString &filtres);

    // fiche PDF d'un seul employé (uniquement ses données)
    bool exporterFichePdf(const Employe &e, const QString &chemin);
    bool exporterExcel(const QString &chemin, QString *erreur = nullptr);

private:
    // données calculées une seule fois pour les deux exports
    struct Indicateurs {
        int total = 0, administrateurs = 0, organisateurs = 0, jury = 0;
        int competitionsActives = 0, alertes = 0, sansResponsable = 0;
    };
    Indicateurs indicateurs() const;
    QList<QPair<QString, int> > repartitionRoles() const;
    QList<QPair<QString, int> > repartitionCharge() const;
    QString categorie(const Employe &e) const;            // Libre, Normal, Complet, En alerte, Non concerné
    QString nomsResponsables(const CompetitionGeree &c) const;
    QString competitionsActives(const Employe &e) const;  // « Nom (dates) ; ... »

    QList<Employe> selection;
    QList<CompetitionGeree> competitions;
    QMap<int, QString> nomsEmployes;                      // ID_EMPLOYE -> « Prénom Nom »
    QString auteur;
    QString filtres;
};

#endif // RAPPORTEMPLOYE_H
