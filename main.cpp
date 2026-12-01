#include "hacktime.h"
#include "connection.h"

#include <QApplication>
#include <QIcon>
#include <QMessageBox>
#include <QPalette>
#include <QStyleHints>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    a.setApplicationName("HackTime");
    a.setStyle("Fusion");   // même rendu pour tous les modules

    // Thème clair forcé : si Windows est en mode sombre, Qt (Fusion) passe le fond en noir et le
    // texte en blanc, ce qui rend les champs, listes et boutons illisibles.
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    a.styleHints()->setColorScheme(Qt::ColorScheme::Light);
#endif
    QPalette clair;
    clair.setColor(QPalette::Window,          QColor("#F8FAFC"));
    clair.setColor(QPalette::WindowText,      QColor("#0F172A"));
    clair.setColor(QPalette::Base,            QColor("#FFFFFF"));
    clair.setColor(QPalette::AlternateBase,   QColor("#F1F5F9"));
    clair.setColor(QPalette::Text,            QColor("#0F172A"));
    clair.setColor(QPalette::PlaceholderText, QColor("#94A3B8"));
    clair.setColor(QPalette::Button,          QColor("#FFFFFF"));
    clair.setColor(QPalette::ButtonText,      QColor("#0F172A"));
    clair.setColor(QPalette::ToolTipBase,     QColor("#FFFFFF"));
    clair.setColor(QPalette::ToolTipText,     QColor("#0F172A"));
    clair.setColor(QPalette::Highlight,       QColor("#2563EB"));
    clair.setColor(QPalette::HighlightedText, QColor("#FFFFFF"));
    clair.setColor(QPalette::Disabled, QPalette::Text,       QColor("#94A3B8"));
    clair.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#94A3B8"));
    a.setPalette(clair);
    a.setWindowIcon(QIcon(":/images/icon.png"));

    // connexion commune à la base Oracle (classe Connection, Singleton)
    Connection &c = Connection::createInstance();
    if (c.createConnection())
        QMessageBox::information(nullptr, "Base de données", "Connexion réussie.");
    else
        QMessageBox::critical(nullptr, "Base de données", "Échec de la connexion :\n" + c.lastError());

    HackTime w;
    w.show();
    return a.exec();
}
