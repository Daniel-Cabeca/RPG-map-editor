#include "auth/authmenu.h"
#include <QApplication>
#include <QFile>
#include <QTextStream>

// ============================================================================
// Point d'entrée de l'application cliente
// ============================================================================

int main(int argc, char *argv[])
{
    // Initialise l'application Qt et la boucle d'événements principale
    QApplication a(argc, argv);

    // ------------------------------------------------------------------------
    // Chargement optionnel de la feuille de style globale de l'application
    // ------------------------------------------------------------------------
    QFile file(":/styles/app.qss");
    if (file.open(QFile::ReadOnly | QFile::Text)) {
        QTextStream stream(&file);

        // Applique le style à toute l'application cliente
        a.setStyleSheet(stream.readAll());
        file.close();
    }

    // ------------------------------------------------------------------------
    // Création et affichage de la première fenêtre : le menu d'authentification
    // ------------------------------------------------------------------------
    AuthMenu w;
    w.show();

    // Lance la boucle d'événements Qt
    return a.exec();
}