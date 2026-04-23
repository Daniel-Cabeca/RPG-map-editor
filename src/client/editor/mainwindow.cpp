#include "mainwindow.h"
#include "editor/tools/outilbrosse.h"
#include "editor/tools/outilgomme.h"
#include "editor/mainwindow/minimap.h"
#include "./ui_mainwindow.h"
#include "editor/layers/layermanager.h"
#include "editor/layers/layer.h"
#include "editor/layers/pixelLayer.h"
#include "projects/rpgmap_archive.h"

// Inclusions de base
#include <QTimer>
#include <QShortcut>

// Constante globale (si elle n'est pas déjà dans le .h)
constexpr int REFRESH_RATE = 5; 

MainWindow::MainWindow(int mapWidthPx, int mapHeightPx, int scaleMeters, int scalePixels, QWidget *parent)
    : MainWindow(-1, ProjectRole::Owner, mapWidthPx, mapHeightPx, scaleMeters, scalePixels, parent)
{
}

MainWindow::MainWindow(int projectId, ProjectRole myProjectRole, int mapWidthPx, int mapHeightPx, int scaleMeters, int scalePixels, QWidget *parent)
    : QMainWindow(parent)
    , m_projectId(projectId)
    , m_myProjectRole(myProjectRole)
    , ui(new Ui::MainWindow)
    , sprites(projectId >= 0 ? QString::number(projectId) : QString())
    , layer_manager(qMax(1, mapWidthPx), qMax(1, mapHeightPx))
    , m_mapWidthPx(qMax(1, mapWidthPx))
    , m_mapHeightPx(qMax(1, mapHeightPx))
    , m_scaleMeters(qMax(1, scaleMeters))
    , m_scalePixels(qMax(1, scalePixels))
    , m_metersPerPixel(static_cast<double>(qMax(1, scaleMeters)) / static_cast<double>(qMax(1, scalePixels)))
{
    ui->setupUi(this);
    layer_manager.setDefaultSpriteLoader(&sprites);

    disableEditingTools(); // si spectateur, désactiver les outils d'édition

    initializeProjectMenuAndToolbar();
    initializeSpriteDockAndDnD();
    initializeShortcutsAndTracking();
    initializeEditorConnections();
    initializeStatusWidgetsAndInitialState();
    // Assure-toi que initializeChattingWindow() est bien définie quelque part !
    initializeChattingWindow(); 
}

MainWindow::~MainWindow() {
    delete ui;
}