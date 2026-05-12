#include "auth/authmenu.h"
#include <QApplication>
#include <QColor>
#include <QFile>
#include <QPalette>
#include <QStyleFactory>
#include <QTextStream>
#include <QLoggingCategory>

// ============================================================================
// Point d'entrée de l'application cliente
// ============================================================================

int main(int argc, char *argv[])
{
    // Enlever "qt.qpa.wayland.textinput=false" côté client
    QLoggingCategory::setFilterRules(QStringLiteral("qt.qpa.wayland.textinput=false"));

    // Initialise l'application Qt et la boucle d'événements principale
    QApplication a(argc, argv);

    // ------------------------------------------------------------------------
    // Force un style Qt uniforme sur toutes les plateformes afin d'éviter
    // les différences de rendu liées au thème natif de l'OS
    // ------------------------------------------------------------------------
    a.setStyle(QStyleFactory::create("Fusion"));

    // ------------------------------------------------------------------------
    // Applique une palette sombre de base pour que les widgets non stylés
    // explicitement (viewport, scroll areas, etc.) restent cohérents
    // ------------------------------------------------------------------------
    QPalette darkPalette;
    darkPalette.setColor(QPalette::Window, QColor("#1e1f22"));
    darkPalette.setColor(QPalette::WindowText, QColor("#f2f4f8"));
    darkPalette.setColor(QPalette::Base, QColor("#23252b"));
    darkPalette.setColor(QPalette::AlternateBase, QColor("#262930"));
    darkPalette.setColor(QPalette::ToolTipBase, QColor("#23252b"));
    darkPalette.setColor(QPalette::ToolTipText, QColor("#f2f4f8"));
    darkPalette.setColor(QPalette::Text, QColor("#f2f4f8"));
    darkPalette.setColor(QPalette::Button, QColor("#353840"));
    darkPalette.setColor(QPalette::ButtonText, QColor("#f2f4f8"));
    darkPalette.setColor(QPalette::BrightText, Qt::white);
    darkPalette.setColor(QPalette::Highlight, QColor("#4f8cff"));
    darkPalette.setColor(QPalette::HighlightedText, Qt::white);
    darkPalette.setColor(QPalette::PlaceholderText, QColor("#8b93a1"));
    a.setPalette(darkPalette);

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
