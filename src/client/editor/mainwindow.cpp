#include "mainwindow.h"
#include "editor/tools/outilbrosse.h"
#include "editor/tools/outilgomme.h"
#include "editor/tools/outilremplissage.h"
#include "editor/mainwindow/minimap.h"
#include "./ui_mainwindow.h"
#include "editor/layers/layermanager.h"
#include "editor/layers/layer.h"
#include "editor/layers/pixelLayer.h"

#include <QColorDialog>
#include <QAction>
#include <QMessageBox>
#include <QVector>
#include <QBuffer>
#include <QKeyEvent>
#include <QMimeData>
#include <QWebSocket>
#include <QAbstractSocket>
#include <QCloseEvent>
#include <QPainter>
#include <QToolButton>
#include <QMenu>
#include <QPolygon>
#include <QHBoxLayout>
#include <QCheckBox>
#include <QSet>
#include <QSizePolicy>
#include <QtGlobal>
#include <QLabel>
#include <QStatusBar>
#include <QShortcut>
#include <algorithm>
#include <QVector2D>
#include <numeric>
#include <QInputDialog>
#include "outilremplissage.h"
#include <random>
#include <QUuid>

// ============================================================================
// Configuration globale de l'éditeur
// ============================================================================

constexpr int REFRESH_RATE = 100; //in ms, refresh rate of sending to the server

// ============================================================================
// Construction de la fenêtre principale et initialisation de l'éditeur
// ============================================================================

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

    initializeProjectMenuAndToolbar();
    initializeSpriteDockAndDnD();
    initializeShortcutsAndTracking();
    initializeEditorConnections();
    initializeStatusWidgetsAndInitialState();
    initializeChattingWindow();

    updateEditingPerms(); //si viewer, desactiver les outils d'edition
}

MainWindow::~MainWindow() {
    delete ui;
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_ws && m_ws->state() == QAbstractSocket::ConnectedState && m_projectId > 0) {
        QJsonObject fullMessage;
        fullMessage["type"] = "req.project.leave_room";
        fullMessage["payload"] = QJsonObject{};

        m_ws->sendTextMessage(QString::fromUtf8(
            QJsonDocument(fullMessage).toJson(QJsonDocument::Compact)
        ));
        m_ws->flush();
    }

    QMainWindow::closeEvent(event);
}

void MainWindow::initializeProjectMenuAndToolbar() {
    if (ui->menubar) {
        QMenu* projectMenu = ui->menubar->addMenu(QStringLiteral("Exporter"));
        QAction* exportImageAction = projectMenu->addAction(QStringLiteral("Exporter l'image …"));
        QAction* exportArchiveAction = projectMenu->addAction(QStringLiteral("Exporter .rpgmap …"));

        connect(exportImageAction, &QAction::triggered, this, &MainWindow::promptExportImage);
        connect(exportArchiveAction, &QAction::triggered, this, &MainWindow::promptExportArchive);
    }

    setupModeButtons();
    setupOffsetButtons();
    setupAddLayerButton();
    updateTopToolbarLayout();
}

void MainWindow::initializeSpriteDockAndDnD() {
    m_spriteSelector = new sprite_window(this);
    addDockWidget(Qt::RightDockWidgetArea, m_spriteSelector);
    m_spriteSelector->hide();
    reloadSpriteWindow();

    connect(m_spriteSelector, &sprite_window::spriteToggled, this, [this](int index, bool selected) {
        if (selected != this->sprites.isSelected(index)) {
            this->sprites.toggle_sprite_selection(index);
        }
        const QVector<int> selectedSprites = this->sprites.getSelectedIndices();
        this->m_spriteSelector->setSelectedSprites(selectedSprites);
        this->m_selectedSpritePlacementIndex = selectedSprites.isEmpty() ? -1 : selectedSprites.last();
        this->m_shapeDrawMode = ShapeDrawMode::None;
        this->m_isDraggingShape = false;
        this->updateShapesButtonLabel();

        if (this->m_interactionMode == InteractionMode::Fill) {
            // Met à jour l'aperçu en direct avec le(s) nouveau(x) sprite(s)
            if (auto* fillTool = dynamic_cast<outilremplissage*>(this->toolManager.getActiveTool())) {
                fillTool->genererApercu();
                this->update(); // Redessine le canvas
            }
        }

        else if (!selectedSprites.isEmpty()) {
            this->toolManager.setActiveTool(this->toolManager.getTools()[0]);
            this->setInteractionMode(InteractionMode::Brush);
            this->update_curseur();
        }
    });

    connect(m_spriteSelector, &sprite_window::spriteDoubleClicked, this, [this](int index) {
        if (!this->sprites.isSelected(index)) {
            this->sprites.toggle_sprite_selection(index);
        }

        const QVector<int> selectedSprites = this->sprites.getSelectedIndices();
        this->m_spriteSelector->setSelectedSprites(selectedSprites);
        this->m_selectedSpritePlacementIndex = selectedSprites.isEmpty() ? -1 : selectedSprites.last();
        this->m_shapeDrawMode = ShapeDrawMode::None;
        this->m_isDraggingShape = false;
        this->updateShapesButtonLabel();

        if (this->m_interactionMode == InteractionMode::Fill) {
            if (auto* fillTool = dynamic_cast<outilremplissage*>(this->toolManager.getActiveTool())) {
                fillTool->genererApercu();
                this->update();
            }
        }
        else {
            this->toolManager.setActiveTool(this->toolManager.getTools()[0]);
            this->setInteractionMode(InteractionMode::Brush);
            this->update_curseur();
            this->placeSpriteOnMap(index, defaultSpriteDropWorldPos());
        }
    });

    connect(m_spriteSelector, &sprite_window::addSpriteRequested, this, [this]() {
        QVector<QImage> importedSprites;
        if (this->sprites.addSprite(this->m_spriteSelector, &importedSprites)) {
            this->reloadSpriteWindow();
            if (!importedSprites.isEmpty()) {
                this->sendProjectSpritesSync(importedSprites);
            }
        }
    });

    connect(m_spriteSelector, &QDockWidget::visibilityChanged, this, [this](bool){
        QTimer::singleShot(50, this, &MainWindow::repositionChat);
    });

    setAcceptDrops(true);
}

void MainWindow::initializeShortcutsAndTracking() {
    const QList<QWidget*> widgetsUI = {
        ui->layerPanel,
        ui->layerList,
        ui->btn_addLayer,
        ui->btn_removeLayer,
        ui->minimapContainer,
        ui->btn_brosse,
        ui->btn_gomme,
        ui->btn_couleur,
        ui->sliderTaille,
        ui->sliderOpacite,
        ui->opacityTitleLabel,
        ui->opacityLabel,
        ui->menubar,
        ui->statusbar,
        ui->sprites,
        ui->slider_espacement,
        m_btnObjectSelection,
        m_btnLayerOffset,
        m_btnShapes,
        m_btnOffsetReset
    };

    for (QWidget* w : widgetsUI) {
        if (w) {
            w->setCursor(Qt::ArrowCursor);
        }
    }

    auto addMoveShortcut = [&](int key, const QPointF& d) {
        auto* act = new QAction(this);
        act->setShortcut(QKeySequence(key));
        act->setShortcutContext(Qt::ApplicationShortcut);
        addAction(act);
        connect(act, &QAction::triggered, this, [this, d] {
            m_camera += d * (50.0 / m_zoom);
            update();
        });
    };

    addMoveShortcut(Qt::Key_Left,  QPointF(-1, 0));
    addMoveShortcut(Qt::Key_Right, QPointF(+1, 0));
    addMoveShortcut(Qt::Key_Up,    QPointF(0, -1));
    addMoveShortcut(Qt::Key_Down,  QPointF(0, +1));
    addMoveShortcut(Qt::Key_Z,     QPointF(0, -1));
    addMoveShortcut(Qt::Key_S,     QPointF(0, +1));
    addMoveShortcut(Qt::Key_Q,     QPointF(-1, 0));
    addMoveShortcut(Qt::Key_D,     QPointF(+1, 0));

    auto* undoShortcut = new QShortcut(QKeySequence::Undo, this);
    undoShortcut->setContext(Qt::WindowShortcut);
    connect(undoShortcut, &QShortcut::activated, this, [this] {
        // Le garde-fou anti-spam est dans sendUndoRequest() :
        // si un Ctrl+Z est déjà en cours, celui-ci sera ignoré.
        sendUndoRequest();
    });

    auto* copyShortcut = new QShortcut(QKeySequence::Copy, this);
    copyShortcut->setContext(Qt::WindowShortcut);
    connect(copyShortcut, &QShortcut::activated, this, [this] {
        copySelectedObjects();
    });

    auto* pasteShortcut = new QShortcut(QKeySequence::Paste, this);
    pasteShortcut->setContext(Qt::WindowShortcut);
    connect(pasteShortcut, &QShortcut::activated, this, [this] {
        // Coller crée de nouveaux objets. On bloque donc ce raccourci pendant
        // une annulation serveur pour éviter de modifier le projet entre la
        // demande Ctrl+Z et sa réponse.
        if (m_undoRequestInProgress) {
            showUndoInProgressMessage();
            return;
        }

        pasteCopiedObjects();
    });

    auto* backAction = new QAction(QStringLiteral("← Projets"), this);
    if (ui->menubar) {
        ui->menubar->addAction(backAction);
    }
    connect(backAction, &QAction::triggered, this, &QWidget::close);

    setWindowTitle("RPG Layer Editor - Paint App");
    setMouseTracking(true);

    if (centralWidget()) {
        enableMouseTrackingRecursively(centralWidget());
    }

    update_curseur();
}

void MainWindow::initializeEditorConnections() {
    connect(ui->btn_brosse, &QPushButton::clicked, this, &MainWindow::choix_brosse);
    connect(ui->btn_gomme,  &QPushButton::clicked, this, &MainWindow::choix_gomme);
    connect(ui->sprites, &QPushButton::clicked, this, &MainWindow::toggle_sprite_window);

    connect(ui->slider_espacement, &QSlider::valueChanged, [this](int value) {
        sprites.setEspacement(value);
    });
    ui->slider_espacement->setValue(static_cast<int>(sprites.getEspacement() * 100));

    connect(ui->sliderTaille, &QSlider::valueChanged, this, [this](int v) {
        updateToolSizeLabel(v);
        changer_taille(v);
        if (toolManager.getActiveTool()) {
            update_curseur();
        }
    });

    connect(ui->sliderOpacite, &QSlider::valueChanged, this, [this](int v) {
        ui->opacityLabel->setText(QString::number(v) + " %");
        changer_opacite(v);
    });

    connect(ui->btn_couleur, &QPushButton::clicked, this, &MainWindow::changer_couleur);

    connect(ui->btn_removeLayer, &QPushButton::clicked, this, &MainWindow::onRemoveLayer);
    connect(ui->layerList, &QListWidget::itemClicked, this, &MainWindow::onLayerClicked);
    connect(ui->layerList, &QListWidget::itemChanged, this, &MainWindow::onLayerVisibilityChanged);

    for (outil* o : toolManager.getTools()) {
        if (auto* fillTool = dynamic_cast<outilremplissage*>(o)) {
            fillTool->setSpriteLoader(&sprites);
        }
    }

    m_timerReseau = new QTimer(this);
    m_timerReseau->setInterval(REFRESH_RATE);
    connect(m_timerReseau, &QTimer::timeout, this, &MainWindow::envoyerTraitEnCours);
}

void MainWindow::initializeStatusWidgetsAndInitialState() {
    m_minimap = new Minimap(&layer_manager, this, ui->minimapContainer);
    QVBoxLayout* minimapLayout = new QVBoxLayout(ui->minimapContainer);
    minimapLayout->setContentsMargins(0, 0, 0, 0);
    minimapLayout->setSpacing(6);
    minimapLayout->addWidget(m_minimap, 1);

    auto* zoomControls = new QWidget(ui->minimapContainer);
    auto* zoomLayout = new QHBoxLayout(zoomControls);
    zoomLayout->setContentsMargins(0, 0, 0, 0);
    zoomLayout->setSpacing(12);
    zoomLayout->setAlignment(Qt::AlignCenter);

    m_btnZoomIn = new QPushButton(QStringLiteral("+"), zoomControls);
    m_btnZoomOut = new QPushButton(QStringLiteral("−"), zoomControls);

    const QString zoomButtonStyle = QStringLiteral(
        "QPushButton {"
        "  background-color: white;"
        "  color: black;"
        "  border: none;"
        "  border-radius: 14px;"
        "  font-size: 20px;"
        "  font-weight: bold;"
        "  min-width: 28px;"
        "  max-width: 28px;"
        "  min-height: 28px;"
        "  max-height: 28px;"
        "}"
        "QPushButton:hover { background-color: #e5e7eb; }"
        "QPushButton:pressed { background-color: #d1d5db; }"
    );

    auto configureZoomButton = [&zoomButtonStyle](QPushButton* button) {
        button->setStyleSheet(zoomButtonStyle);
        button->setCursor(Qt::ArrowCursor);
        button->setFocusPolicy(Qt::NoFocus);
    };
    configureZoomButton(m_btnZoomIn);
    configureZoomButton(m_btnZoomOut);

    zoomLayout->addWidget(m_btnZoomIn);
    zoomLayout->addWidget(m_btnZoomOut);
    minimapLayout->addWidget(zoomControls, 0, Qt::AlignHCenter);

    connect(m_btnZoomIn, &QPushButton::clicked, this, [this]() {
        zoomAtViewportCenter(1.15);
    });
    connect(m_btnZoomOut, &QPushButton::clicked, this, [this]() {
        zoomAtViewportCenter(1.0 / 1.15);
    });

    updateLeftPanelLayout();

    if (ui->statusbar) {
        m_scaleIndicator = new QLabel(this);
        m_scaleIndicator->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_scaleIndicator->setMinimumWidth(260);
        m_scaleIndicator->setStyleSheet(QStringLiteral("QLabel { color: #f2f4f8; padding-right: 8px; }"));
        ui->statusbar->addPermanentWidget(m_scaleIndicator, 1);
    }

    updateModeButtons();
    updateBrushOpacityControls();
    updateLayerDisplay();
    updateScaleIndicator();
    updateToolSizeLabel(ui->sliderTaille->value());
}

void MainWindow::initializeChattingWindow(){
    m_chat = new ChatBox(ui->centralwidget);
    m_chat->raise(); // Toujours a l'avant de la fenetre

    // Connexion a la logique du chat
    connect(m_chat, &ChatBox::messageSent, this, [this](const QString &text) {
        sendChatMessage(text);
    });
}

void MainWindow::onLiveRoleChanged(ProjectId p_id, UserId userId, ProjectRole role){
    if (p_id != m_projectId || userId != m_myUserId) return;

    m_myProjectRole = role;
    updateEditingPerms();
}