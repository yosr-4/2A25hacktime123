#include "client.h"

Client::Client() {
    cin = "";
    nom = "";
    prenom = "";
    age = 0;
}

Client::Client(QString cin, QString nom, QString prenom, int age) {
    this->cin = cin;
    this->nom = nom;
    this->prenom = prenom;
    this->age = age;
}

bool Client::ajouter() {
    QSqlQuery query;
    query.prepare("INSERT INTO CLIENT (CIN, NOM, PRENOM, AGE) "
                  "VALUES (:cin, :nom, :prenom, :age)");
    query.bindValue(":cin", cin);
    query.bindValue(":nom", nom);
    query.bindValue(":prenom", prenom);
    query.bindValue(":age", age);
    return query.exec();
}

QSqlQueryModel* Client::afficher() {
    QSqlQueryModel* model = new QSqlQueryModel();
    model->setQuery("SELECT * FROM CLIENT");
    model->setHeaderData(0, Qt::Horizontal, QObject::tr("CIN"));
    model->setHeaderData(1, Qt::Horizontal, QObject::tr("Nom"));
    model->setHeaderData(2, Qt::Horizontal, QObject::tr("Prénom"));
    model->setHeaderData(3, Qt::Horizontal, QObject::tr("Âge"));
    return model;
}

bool Client::supprimer(QString cin) {
    QSqlQuery query;
    query.prepare("DELETE FROM CLIENT WHERE CIN = :cin");
    query.bindValue(":cin", cin);
    return query.exec();
}

bool Client::modifier(QString cin, QString nom, QString prenom, int age) {
    QSqlQuery query;
    query.prepare("UPDATE CLIENT SET NOM = :nom, PRENOM = :prenom, AGE = :age WHERE CIN = :cin");
    query.bindValue(":cin", cin);
    query.bindValue(":nom", nom);
    query.bindValue(":prenom", prenom);
    query.bindValue(":age", age);
    return query.exec();
}