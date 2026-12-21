#ifndef CLIENT_H
#define CLIENT_H

#include <QString>
#include <QSqlQuery>
#include <QSqlQueryModel>

class Client {
private:
    QString cin;
    QString nom;
    QString prenom;
    int age;

public:
    // Constructeurs
    Client();
    Client(QString cin, QString nom, QString prenom, int age);

    // Getters
    QString getCin() { return cin; }
    QString getNom() { return nom; }
    QString getPrenom() { return prenom; }
    int getAge() { return age; }

    // Setters
    void setCin(QString cin) { this->cin = cin; }
    void setNom(QString nom) { this->nom = nom; }
    void setPrenom(QString prenom) { this->prenom = prenom; }
    void setAge(int age) { this->age = age; }

    // Opérations CRUD
    bool ajouter();
    QSqlQueryModel* afficher();
    bool supprimer(QString cin);
    bool modifier(QString cin, QString nom, QString prenom, int age);
};

#endif // CLIENT_H