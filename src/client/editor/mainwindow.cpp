#include "mainwindow.h"
#include "editor/tools/outilbrosse.h"
#include "editor/tools/outilgomme.h"
#include "minimap.h"
#include "./ui_mainwindow.h"
#include "editor/layers/layermanager.h"
#include "editor/layers/layer.h"
#include "editor/layers/pixelLayer.h"
#include "projects/rpgmap_archive.h"

#include <QColorDialog>
#include <QAction>
#include <QActionGroup>
#include <QFileDialog>
#include <QFileInfo>
#include <QImageWriter>
#include <QMenuBar>
#include <QMessageBox>
#include <QVector>
#include <QBuffer>
#include <QKeyEvent>
#include <QMimeData>
#include <QWebSocket>
#include <QPainter>
#include <QToolButton>
#include <QMenu>
#include <QPolygon>
#include <QHBoxLayout>
#include <QCheckBox>
#include <QSet>
#include <QSizePolicy>
#include <QUuid>
#include <QtGlobal>
#include <QLabel>
#include <QRegularExpression>
#include <QStatusBar>
#include <QShortcut>
#include <algorithm>
#include <QVector2D>
#include <numeric>
#include <QInputDialog>

// ============================================================================
// Fonctions utilitaires locales au fichier
// ============================================================================

namespace {
constexpr const char* SPRITE_MIME_TYPE = "application/x-rpg-sprite-index";
constexpr double SHAPE_PI = 3.14159265358979323846;

QString brushShapeName(StrokeShape shape)
{
    switch (shape) {
    case StrokeShape::Square:  return QStringLiteral("Carrée");
    case StrokeShape::Diamond: return QStringLiteral("Losange");
    case StrokeShape::Round:
    default:                   return QStringLiteral("Ronde");
    }
}

QString brushShapeToPayload(StrokeShape shape)
{
    switch (shape) {
    case StrokeShape::Square:  return QStringLiteral("square");
    case StrokeShape::Diamond: return QStringLiteral("diamond");
    case StrokeShape::Round:
    default:                   return QStringLiteral("round");
    }
}

StrokeShape brushShapeFromPayload(const QString& shape)
{
    if (shape == QStringLiteral("square")) {
        return StrokeShape::Square;
    }
    if (shape == QStringLiteral("diamond")
        || shape == QStringLiteral("flat")
        || shape == QStringLiteral("line")) {
        return StrokeShape::Diamond;
    }
    return StrokeShape::Round;
}

void appendUniquePoint(QVector<QPoint>& points, const QPoint& point)
{
    if (points.isEmpty() || points.last() != point) {
        points.append(point);
    }
}

void appendLinePoints(QVector<QPoint>& points, QPoint start, QPoint end)
{
    int x0 = start.x();
    int y0 = start.y();
    const int x1 = end.x();
    const int y1 = end.y();

    const int dx = std::abs(x1 - x0);
    const int sx = (x0 < x1) ? 1 : -1;
    const int dy = -std::abs(y1 - y0);
    const int sy = (y0 < y1) ? 1 : -1;
    int err = dx + dy;

    while (true) {
        appendUniquePoint(points, QPoint(x0, y0));
        if (x0 == x1 && y0 == y1) {
            break;
        }
        const int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}
QString encodeImageToBase64Png(const QImage& image)
{
    if (image.isNull()) {
        return QString();
    }

    QByteArray pngBytes;
    QBuffer buffer(&pngBytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return QString::fromLatin1(pngBytes.toBase64());
}

QImage decodeImageFromBase64Png(const QString& base64)
{
    if (base64.isEmpty()) {
        return QImage();
    }

    const QByteArray bytes = QByteArray::fromBase64(base64.toLatin1());
    QImage image;
    image.loadFromData(bytes, "PNG");
    return image;
}

QString defaultProjectFileStem(const QString& name)
{
    QString stem = name.trimmed();
    if (stem.isEmpty()) {
        stem = QStringLiteral("project");
    }

    stem.replace(QRegularExpression(QStringLiteral(R"([^A-Za-z0-9_\-]+)")), QStringLiteral("_"));
    stem.replace(QRegularExpression(QStringLiteral(R"(_+)")), QStringLiteral("_"));
    stem.remove(QRegularExpression(QStringLiteral(R"(^_+|_+$)")));

    if (stem.isEmpty()) {
        stem = QStringLiteral("project");
    }
    return stem;
}
}

// ============================================================================
// Configuration globale de l'éditeur
// ============================================================================

int REFRESH_RATE = 5; //in ms, refresh rate of sending to the server
float BRUSH_SIZE_INCREMENT = 10; // incrément interne en pixels équivalents

// ============================================================================
// Construction de la fenêtre principale et initialisation de l'éditeur
// ============================================================================

MainWindow::MainWindow(int mapWidthPx, int mapHeightPx, int scaleMeters, int scalePixels, QWidget *parent)
    : MainWindow(-1, ProjectRole::Owner, mapWidthPx, mapHeightPx, scaleMeters, scalePixels, parent)
{
}

MainWindow::MainWindow(int myUserId, ProjectRole myProjectRole, int mapWidthPx, int mapHeightPx, int scaleMeters, int scalePixels, QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_myUserId(myUserId)
    , m_myProjectRole(myProjectRole)
    , layer_manager(qMax(1, mapWidthPx), qMax(1, mapHeightPx))
    , m_mapWidthPx(qMax(1, mapWidthPx))
    , m_mapHeightPx(qMax(1, mapHeightPx))
    , m_scaleMeters(qMax(1, scaleMeters))
    , m_scalePixels(qMax(1, scalePixels))
    , m_metersPerPixel(static_cast<double>(qMax(1, scaleMeters)) / static_cast<double>(qMax(1, scalePixels)))
{
    // Initialise les widgets générés par Qt Designer et branche le chargeur
    // de sprites par défaut utilisé par le gestionnaire de couches.
    ui->setupUi(this);
    layer_manager.setDefaultSpriteLoader(&sprites);

    disableEditingTools();      //si spectateur, desactiver les outils d'edition

    if (ui->menubar) {
        QMenu* projectMenu = ui->menubar->addMenu(QStringLiteral("Projet"));
        QAction* exportImageAction = projectMenu->addAction(QStringLiteral("Exporter l'image…"));
        QAction* exportArchiveAction = projectMenu->addAction(QStringLiteral("Exporter le projet (.rpgmap)…"));

        connect(exportImageAction, &QAction::triggered, this, &MainWindow::promptExportImage);
        connect(exportArchiveAction, &QAction::triggered, this, &MainWindow::promptExportArchive);
    }

    // Prépare les boutons de modes puis positionne la barre d'outils supérieure.
    setupModeButtons();
    setupOffsetButtons();
    updateTopToolbarLayout();

    // ------------------------------------------------------------------------
    // Sélecteur de sprites dockable : ouverture, synchronisation de la sélection
    // et insertion rapide d'un sprite sur double-clic.
    // ------------------------------------------------------------------------
    m_spriteSelector = new sprite_window(this); //pour le sélecteur de sprites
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

        if (!selectedSprites.isEmpty()) {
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
        this->toolManager.setActiveTool(this->toolManager.getTools()[0]);
        this->setInteractionMode(InteractionMode::Brush);
        this->update_curseur();
        this->placeSpriteOnMap(index, defaultSpriteDropWorldPos());
    });
    connect(m_spriteSelector, &sprite_window::addSpriteRequested, this, [this]() {
        if (this->sprites.addSprite(this->m_spriteSelector)) {
            this->reloadSpriteWindow();
        }
    });
    setAcceptDrops(true); // Allow the window to receive drops

    // Les widgets d'interface gardent un curseur standard afin de réserver
    // les curseurs spéciaux à la zone de dessin.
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
        if (w) w->setCursor(Qt::ArrowCursor);
    }

    // Raccourcis de navigation clavier dans la carte (flèches + ZQSD).
    auto addMoveShortcut = [&](int key, const QPointF& d){
        auto* act = new QAction(this);
        act->setShortcut(QKeySequence(key));
        act->setShortcutContext(Qt::ApplicationShortcut);
        this->addAction(act);
        connect(act, &QAction::triggered, this, [this, d]{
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

    // Raccourcis Ctrl+... robustes même quand le focus est sur un widget enfant.
    auto* undoShortcut = new QShortcut(QKeySequence::Undo, this);
    undoShortcut->setContext(Qt::WindowShortcut);
    connect(undoShortcut, &QShortcut::activated, this, [this] {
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
        pasteCopiedObjects();
    });

    // Action rapide pour revenir à la fenêtre des projets.
    auto* backAction = new QAction(QStringLiteral("\u2190 Projets"), this);
    ui->menubar->addAction(backAction);
    connect(backAction, &QAction::triggered, this, &QWidget::close);

    this->setWindowTitle("RPG Layer Editor - Paint App");
    this->setMouseTracking(true);

    if (centralWidget()) {
        enableMouseTrackingRecursively(centralWidget());
    }

    update_curseur();

    // La minimap reflète l'état courant des couches et de la caméra.
    m_minimap = new Minimap(&layer_manager, this, ui->minimapContainer);
    QVBoxLayout* minimapLayout = new QVBoxLayout(ui->minimapContainer);
    minimapLayout->setContentsMargins(0, 0, 0, 0);
    minimapLayout->addWidget(m_minimap);

    // Appel initial du layout gauche (APRÈS updateTopToolbarLayout)
    updateLeftPanelLayout();

    // ===== CONNEXIONS OUTILS =====
    connect(ui->btn_brosse, &QPushButton::clicked, this, &MainWindow::choix_brosse);
    connect(ui->btn_gomme,  &QPushButton::clicked, this, &MainWindow::choix_gomme);
    connect(ui->sprites, &QPushButton::clicked, this, &MainWindow::toggle_sprite_window);
    connect(ui->slider_espacement, &QSlider::valueChanged, [this](int value) {
        sprites.setEspacement(value);
    });
    ui->slider_espacement->setValue(static_cast<int>(sprites.getEspacement() * 100));
    connect(ui->sliderTaille, &QSlider::valueChanged, this, [this](int v){
        updateToolSizeLabel(v);
        changer_taille(v);
        if (toolManager.getActiveTool()) {
            update_curseur();
        }
    });
    connect(ui->sliderOpacite, &QSlider::valueChanged, this, [this](int v){
        ui->opacityLabel->setText(QString::number(v) + " %");
        changer_opacite(v);
    });

    connect(ui->btn_couleur, &QPushButton::clicked, this, &MainWindow::changer_couleur);

    // ===== CONNEXIONS CALQUES =====
    connect(ui->btn_addLayer,    &QPushButton::clicked, this, &MainWindow::onAddLayer);
    connect(ui->btn_removeLayer, &QPushButton::clicked, this, &MainWindow::onRemoveLayer);
    connect(ui->layerList, &QListWidget::itemClicked, this, &MainWindow::onLayerClicked);
    //connect(ui->layerList, &QListWidget::itemDoubleClicked, this, &MainWindow::onLayerDoubleClicked);
    connect(ui->layerList, &QListWidget::itemChanged, this, &MainWindow::onLayerVisibilityChanged);

    // Timer utilisé pour envoyer les traits pixel par paquets pendant le dessin.
    m_timerReseau = new QTimer(this);
    m_timerReseau->setInterval(REFRESH_RATE);
    connect(m_timerReseau, &QTimer::timeout, this, &MainWindow::envoyerTraitEnCours);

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

// ============================================================================
// Conversion pixels/mètres et indicateurs d'échelle
// ============================================================================

QString MainWindow::formatDistanceMeters(double meters) const
{
    const double safeMeters = std::max(0.0, meters);
    if (std::abs(safeMeters - std::round(safeMeters)) < 0.005) {
        return QString::number(qRound64(safeMeters));
    }

    QString text = QString::number(safeMeters, 'f', 2);
    while (text.contains('.') && text.endsWith('0')) {
        text.chop(1);
    }
    if (text.endsWith('.')) {
        text.chop(1);
    }
    return text;
}

double MainWindow::toolSizeMetersFromPixels(double pixels) const
{
    return std::max(0.0, pixels) * m_metersPerPixel;
}

int MainWindow::toolSizePixelsFromMeters(double meters) const
{
    if (m_metersPerPixel <= 0.0) {
        return qMax(1, qRound(meters));
    }

    return qMax(1, qRound(meters / m_metersPerPixel));
}

void MainWindow::updateToolSizeLabel(int sliderValue)
{
    if (!ui || !ui->sizeLabel) {
        return;
    }

    const double meters = toolSizeMetersFromPixels(sliderValue);
    ui->sizeLabel->setText(QStringLiteral("%1 m").arg(formatDistanceMeters(meters)));

    if (ui->sliderTaille) {
        ui->sliderTaille->setToolTip(
            QStringLiteral("Taille de l'outil : %1 m (%2 px internes)")
                .arg(formatDistanceMeters(meters))
                .arg(qMax(1, sliderValue))
        );
    }
}

void MainWindow::updateScaleIndicator()
{
    if (!m_scaleIndicator) {
        return;
    }

    const int gcdValue = std::gcd(m_scaleMeters, m_scalePixels);
    const int reducedMeters = m_scaleMeters / qMax(1, gcdValue);
    const int reducedPixels = m_scalePixels / qMax(1, gcdValue);
    const int screenPixelsSample = 100;
    const double metersForSample = (m_metersPerPixel * screenPixelsSample) / qMax(0.0001, m_zoom);
    const double mapWidthMeters = static_cast<double>(getMapWidth()) * m_metersPerPixel;
    const double mapHeightMeters = static_cast<double>(getMapHeight()) * m_metersPerPixel;

    m_scaleIndicator->setText(
        QStringLiteral("Échelle : %1 m = %2 px | Vue : %3 px écran = %4 m")
            .arg(reducedMeters)
            .arg(reducedPixels)
            .arg(screenPixelsSample)
            .arg(formatDistanceMeters(metersForSample))
    );

    m_scaleIndicator->setToolTip(
        QStringLiteral("Carte : %1 × %2 px (~ %3 × %4 m)")
            .arg(getMapWidth())
            .arg(getMapHeight())
            .arg(formatDistanceMeters(mapWidthMeters))
            .arg(formatDistanceMeters(mapHeightMeters))
    );
}

// ============================================================================
// Mise en page dynamique de l'interface
// ============================================================================

void MainWindow::updateLeftPanelLayout()
{
    QWidget* central = centralWidget();
    if (!central) return;

    constexpr int panelX    = 10;
    constexpr int panelW    = 270;
    constexpr int minimapH  = 180;   // hauteur fixe minimap
    constexpr int gapTop    = 8;     // espace entre toolbar et panel
    constexpr int gapMiddle = 6;     // espace entre layerPanel et minimap
    constexpr int gapBottom = 5;     // marge basse

    const int totalH   = central->height();
    const int minimapY = totalH - minimapH - gapBottom;
    const int layerY   = m_offsetY + gapTop;
    const int layerH   = qMax(60, minimapY - layerY - gapMiddle);

    if (ui->layerPanel)
        ui->layerPanel->setGeometry(panelX, layerY, panelW, layerH);

    if (ui->minimapContainer)
        ui->minimapContainer->setGeometry(panelX, minimapY, panelW, minimapH);
}


void MainWindow::updateTopToolbarLayout()
{
    QWidget* central = centralWidget();
    if (!central) return;

    constexpr int leftMargin = 20;
    constexpr int topMargin = 10;
    constexpr int gap = 16;
    constexpr int rightMargin = 20;
    constexpr int rightColumnWidth = 170;
    constexpr int toolbarHeight = 36;

    if (ui->horizontalLayout) {
        ui->horizontalLayout->setContentsMargins(0, 0, 0, 0);
        ui->horizontalLayout->setSpacing(8);
        const int sizeSliderIndex = ui->horizontalLayout->indexOf(ui->sliderTaille);
        if (sizeSliderIndex >= 0) {
            ui->horizontalLayout->setStretch(sizeSliderIndex, 1);
        }
        const int opacitySliderIndex = ui->horizontalLayout->indexOf(ui->sliderOpacite);
        if (opacitySliderIndex >= 0) {
            ui->horizontalLayout->setStretch(opacitySliderIndex, 1);
        }
    }

    if (ui->sliderTaille) {
        ui->sliderTaille->setMinimumWidth(115);
        ui->sliderTaille->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

    if (ui->sizeLabel) {
        ui->sizeLabel->setMinimumWidth(46);
        ui->sizeLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        ui->sizeLabel->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    }

    if (ui->opacityTitleLabel) {
        ui->opacityTitleLabel->setMinimumWidth(58);
        ui->opacityTitleLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        ui->opacityTitleLabel->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    }

    if (ui->sliderOpacite) {
        ui->sliderOpacite->setMinimumWidth(115);
        ui->sliderOpacite->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

    if (ui->opacityLabel) {
        ui->opacityLabel->setMinimumWidth(50);
        ui->opacityLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        ui->opacityLabel->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    }

    const int availableWidth = central->width() - leftMargin - rightMargin;
    const int leftWidth = qMax(640, availableWidth - rightColumnWidth - gap);
    const int rightX = leftMargin + leftWidth + gap;

    if (ui->layoutWidget) {
        ui->layoutWidget->setGeometry(leftMargin, topMargin, leftWidth, toolbarHeight);
    }

    if (ui->sprites) {
        ui->sprites->setGeometry(rightX, topMargin, rightColumnWidth, 24);
    }

    if (ui->slider_espacement) {
        ui->slider_espacement->setGeometry(rightX, topMargin + 28, rightColumnWidth, 18);
    }

    // ── Fix: calcul dynamique de m_offsetY ──────────────────────────────
    const int menubarH = menuBar() ? menuBar()->height() : 23;
    m_offsetY = menubarH + topMargin + toolbarHeight + 6;
    // ────────────────────────────────────────────────────────────────────────
}
void MainWindow::updateBrushOpacityControls()
{
    const bool brushMode = (m_interactionMode == InteractionMode::Brush && m_selectedSpritePlacementIndex < 0);
    outilbrosse* brosse = dynamic_cast<outilbrosse*>(toolManager.getActiveTool());
    const bool enabled = (brushMode && brosse != nullptr);

    if (ui->opacityTitleLabel) {
        ui->opacityTitleLabel->setEnabled(enabled);
    }
    if (ui->sliderOpacite) {
        ui->sliderOpacite->setEnabled(enabled);
    }
    if (ui->opacityLabel) {
        ui->opacityLabel->setEnabled(enabled);
    }

    if (!brosse || !ui->sliderOpacite || !ui->opacityLabel) {
        return;
    }

    const int opacityPercent = qBound(0, qRound(brosse->getOpacity() * 100.0f), 100);
    const bool wasBlocked = ui->sliderOpacite->blockSignals(true);
    ui->sliderOpacite->setValue(opacityPercent);
    ui->sliderOpacite->blockSignals(wasBlocked);
    ui->opacityLabel->setText(QString::number(opacityPercent) + " %");
}

// ============================================================================
// Configuration des boutons de modes et de la barre d'outils
// ============================================================================

void MainWindow::setupModeButtons()
{
    auto decorateButton = [](QPushButton* button) {
        if (!button) return;
        button->setCheckable(true);
        button->setCursor(Qt::ArrowCursor);
        button->setStyleSheet(
            "QPushButton { padding: 4px 8px; }"
            "QPushButton:checked {"
            " background-color: #3498db;"
            " color: white;"
            " border: 1px solid #1d6fa5;"
            " border-radius: 4px;"
            " font-weight: 600;"
            " }"
        );
    };

    decorateButton(ui->btn_brosse);
    decorateButton(ui->btn_gomme);

    m_btnObjectSelection = new QPushButton(QStringLiteral("🔲 Sélection"), this);
    m_btnLayerOffset     = new QPushButton(QStringLiteral("⤢ Couche"), this);
    decorateButton(m_btnObjectSelection);
    decorateButton(m_btnLayerOffset);

    m_btnShapes = new QToolButton(this);
    m_shapesMenu = new QMenu(m_btnShapes);
    if (m_btnShapes) {
        m_btnShapes->setCursor(Qt::ArrowCursor);
        m_btnShapes->setText(QStringLiteral("⬡ Forme"));
        m_btnShapes->setPopupMode(QToolButton::InstantPopup);
        m_btnShapes->setMenu(m_shapesMenu);
        m_btnShapes->setStyleSheet(QStringLiteral("QToolButton { padding: 4px 8px; }"));
        m_btnShapes->setToolButtonStyle(Qt::ToolButtonTextOnly);
    }

    if (m_shapesMenu) {
        auto* shapeGroup = new QActionGroup(m_shapesMenu);
        shapeGroup->setExclusive(true);
        QAction* circleAction = m_shapesMenu->addAction(QStringLiteral("Ronde"));
        QAction* squareAction = m_shapesMenu->addAction(QStringLiteral("Carrée"));
        QAction* diamondAction = m_shapesMenu->addAction(QStringLiteral("Losange"));
        for (QAction* action : {circleAction, squareAction, diamondAction}) {
            action->setCheckable(true);
            shapeGroup->addAction(action);
        }

        circleAction->setChecked(true);

        connect(circleAction, &QAction::triggered, this, [this]() { setBrushShape(StrokeShape::Round); });
        connect(squareAction, &QAction::triggered, this, [this]() { setBrushShape(StrokeShape::Square); });
        connect(diamondAction, &QAction::triggered, this, [this]() { setBrushShape(StrokeShape::Diamond); });
    }

    if (ui->horizontalLayout) {
        ui->horizontalLayout->insertWidget(0, m_btnObjectSelection);
        ui->horizontalLayout->insertWidget(1, m_btnLayerOffset);
        const int eraserIndex = ui->horizontalLayout->indexOf(ui->btn_gomme);
        if (eraserIndex >= 0) {
            ui->horizontalLayout->insertWidget(eraserIndex + 1, m_btnShapes);
        } else {
            ui->horizontalLayout->addWidget(m_btnShapes);
        }
    }

    connect(m_btnObjectSelection, &QPushButton::clicked, this, &MainWindow::choix_selection_objets);
    connect(m_btnLayerOffset,     &QPushButton::clicked, this, &MainWindow::choix_layer_offset);

    updateShapesButtonLabel();
}

void MainWindow::setupOffsetButtons()
{
    const QString resetBtnStyle = QStringLiteral(
        "QPushButton {"
        "  background-color: #744210; color: #fef3c7;"
        "  border: none; border-radius: 3px;"
        "  font-size: 10px; padding: 3px 6px;"
        "}"
        "QPushButton:hover   { background-color: #975a16; }"
        "QPushButton:pressed { background-color: #52300a; }"
    );

    m_btnOffsetReset = new QPushButton(QStringLiteral("⊙ Reset couche"), this);
    m_btnOffsetReset->setStyleSheet(resetBtnStyle);
    m_btnOffsetReset->setCursor(Qt::ArrowCursor);
    m_btnOffsetReset->setToolTip("Remettre le décalage de la couche active à zéro");

    if (ui->horizontalLayout) {
        ui->horizontalLayout->addWidget(m_btnOffsetReset);
    }

    connect(m_btnOffsetReset, &QPushButton::clicked, this, &MainWindow::onLayerOffsetReset);
}

void MainWindow::updateModeButtons()
{
    if (m_btnObjectSelection)
        m_btnObjectSelection->setChecked(m_interactionMode == InteractionMode::ObjectSelection);
    if (m_btnLayerOffset)
        m_btnLayerOffset->setChecked(m_interactionMode == InteractionMode::LayerOffset);
    if (ui->btn_brosse)
        ui->btn_brosse->setChecked(m_interactionMode == InteractionMode::Brush);
    if (ui->btn_gomme)
        ui->btn_gomme->setChecked(m_interactionMode == InteractionMode::Eraser);
}

void MainWindow::updateShapesButtonLabel()
{
    if (!m_btnShapes) {
        return;
    }

    const QString shapeLabel = brushShapeName(m_brushShape);
    m_btnShapes->setText(QStringLiteral("⬡ %1").arg(shapeLabel));
    m_btnShapes->setToolTip(QStringLiteral("Forme de la brosse/gomme : %1").arg(shapeLabel));
}

void MainWindow::setBrushShape(StrokeShape shape)
{
    m_brushShape = shape;

    const QList<outil*>& tools = toolManager.getTools();
    if (!tools.isEmpty()) {
        if (auto* brush = dynamic_cast<outilbrosse*>(tools[0])) {
            brush->setShape(shape);
        }
    }
    if (tools.size() > 1) {
        if (auto* eraser = dynamic_cast<outilgomme*>(tools[1])) {
            eraser->setShape(shape);
        }
    }

    updateShapesButtonLabel();
    update_curseur();
    refreshCursorForPosition(mapFromGlobal(QCursor::pos()));
}

void MainWindow::setInteractionMode(InteractionMode mode)
{
    m_interactionMode = mode;
    updateModeButtons();
    updateBrushOpacityControls();
    refreshCursorForPosition(mapFromGlobal(QCursor::pos()));
}

// ============================================================================
// Curseur, suivi souris et destruction
// ============================================================================

void MainWindow::enableMouseTrackingRecursively(QWidget* widget) {
    if (!widget) return;
    widget->setMouseTracking(true);
    const auto children = widget->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly);
    for (QWidget* child : children) {
        enableMouseTrackingRecursively(child);
    }
}

void MainWindow::update_curseur() {
    outil* currentTool = toolManager.getActiveTool();
    if (!currentTool) return;

    int d = static_cast<int>(currentTool->getTailleCurseur());
    if (d < 2) d = 2;

    StrokeShape cursorShape = m_brushShape;
    if (auto* brush = dynamic_cast<outilbrosse*>(currentTool)) {
        cursorShape = brush->getShape();
    } else if (auto* eraser = dynamic_cast<outilgomme*>(currentTool)) {
        cursorShape = eraser->getShape();
    }

    QPixmap pixmap(d + 6, d + 6);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(Qt::red, 1));
    painter.setBrush(Qt::NoBrush);

    const QRect rect(1, 1, d + 2, d + 2);
    switch (cursorShape) {
    case StrokeShape::Square:
        painter.drawRect(rect);
        break;

    case StrokeShape::Diamond: {
        const QPoint center = rect.center();
        QPolygon diamond;
        diamond << QPoint(center.x(), rect.top())
                << QPoint(rect.right(), center.y())
                << QPoint(center.x(), rect.bottom())
                << QPoint(rect.left(), center.y());
        painter.drawPolygon(diamond);
        break;
    }

    case StrokeShape::Round:
    default:
        painter.drawEllipse(rect);
        break;
    }

    painter.end();

    m_mapCursor = QCursor(pixmap, pixmap.width() / 2, pixmap.height() / 2);
    refreshCursorForPosition(mapFromGlobal(QCursor::pos()));
}

MainWindow::~MainWindow()
{
    delete ui;
}

QString MainWindow::makeTxnId() const
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

void MainWindow::beginUndoTransaction()
{
    if (m_currentUndoTxnId.isEmpty()) {
        m_currentUndoTxnId = makeTxnId();
    }
}

void MainWindow::endUndoTransaction()
{
    m_currentUndoTxnId.clear();
    clearPendingPixelUndo();
}

void MainWindow::sendUndoRequest()
{
    if (!m_ws || !m_ws->isValid()) {
        return;
    }

    QJsonObject message;
    message["type"] = "req.project.undo";
    message["payload"] = QJsonObject{};
    m_ws->sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
}

void MainWindow::beginPixelStrokeUndo(PixelLayer* layer)
{
    if (!layer) {
        return;
    }

    beginUndoTransaction();
    m_pendingPixelUndoBeforeImage = layer->getImage().copy();
    m_pendingPixelUndoLayerId = layer->getId();
}

void MainWindow::clearPendingPixelUndo()
{
    m_pendingPixelUndoBeforeImage = QImage();
    m_pendingPixelUndoLayerId = -1;
}

QJsonObject MainWindow::makeUndoCommand(const QString& type, const QJsonObject& payload) const
{
    QJsonObject command;
    command["type"] = type;
    command["payload"] = payload;
    return command;
}

void MainWindow::attachUndoMetadata(QJsonObject& payload, const QJsonArray& undoCommands) const
{
    payload["_txnId"] = m_currentUndoTxnId.isEmpty() ? makeTxnId() : m_currentUndoTxnId;
    if (!undoCommands.isEmpty()) {
        payload["_undo"] = undoCommands;
    }
}

QVector<ObjetPlace> MainWindow::snapshotObjectsByIds(const QVector<ObjetPlace>& objects, const QStringList& objectIds) const
{
    QVector<ObjetPlace> snapshots;
    if (objectIds.isEmpty()) {
        return snapshots;
    }

    const QSet<QString> idsSet(objectIds.begin(), objectIds.end());
    for (const ObjetPlace& object : objects) {
        if (idsSet.contains(object.objectId)) {
            snapshots.append(object);
        }
    }

    return snapshots;
}

QVector<ObjetPlace> MainWindow::snapshotObjectsByIds(const ObjectLayer* layer, const QStringList& objectIds) const
{
    if (!layer) {
        return {};
    }

    return snapshotObjectsByIds(layer->getObjects(), objectIds);
}

QJsonArray MainWindow::buildRestoreCommandsForObjects(int layerId, const QVector<ObjetPlace>& objects) const
{
    QJsonArray commands;
    for (const ObjetPlace& object : objects) {
        QJsonObject payload;
        payload["layerId"] = QString::number(layerId);
        payload["spriteIndex"] = -1;
        payload["objectId"] = object.objectId;
        payload["x"] = object.centre.x();
        payload["y"] = object.centre.y();
        payload["size"] = 5;
        payload["imagePngBase64"] = encodeImageToBase64Png(object.sprite);
        commands.append(makeUndoCommand(QStringLiteral("object.sprite.place"), payload));
    }
    return commands;
}

QJsonObject MainWindow::serializeLayerSnapshot(const Layer* layer) const
{
    QJsonObject snapshot;
    if (!layer) {
        return snapshot;
    }

    snapshot["id"] = layer->getId();
    snapshot["name"] = layer->getName();
    snapshot["type"] = layerTypeToString(layer->getType());
    snapshot["visible"] = layer->isVisible();
    snapshot["offsetX"] = layer->getOffset().x();
    snapshot["offsetY"] = layer->getOffset().y();
    snapshot["stackIndex"] = layer_manager.getIdxLayer(layer->getId());

    if (const auto* pixelLayer = dynamic_cast<const PixelLayer*>(layer)) {
        snapshot["imagePngBase64"] = encodeImageToBase64Png(pixelLayer->getImage());
    } else if (const auto* objectLayer = dynamic_cast<const ObjectLayer*>(layer)) {
        QJsonArray objectsArray;
        for (const ObjetPlace& object : objectLayer->getObjects()) {
            QJsonObject objectJson;
            objectJson["objectId"] = object.objectId;
            objectJson["x"] = object.centre.x();
            objectJson["y"] = object.centre.y();
            objectJson["spritePngBase64"] = encodeImageToBase64Png(object.sprite);
            objectsArray.append(objectJson);
        }
        snapshot["objects"] = objectsArray;
    }

    return snapshot;
}

QJsonArray MainWindow::buildRestoreCommandsForLayerSnapshot(const QJsonObject& layerSnapshot) const
{
    QJsonArray commands;
    if (layerSnapshot.isEmpty()) {
        return commands;
    }

    const int layerId = layerSnapshot.value("id").toInt(-1);
    const QString layerName = layerSnapshot.value("name").toString();
    const QString layerType = layerSnapshot.value("type").toString();
    if (layerId < 0 || layerType.isEmpty()) {
        return commands;
    }

    QJsonObject createPayload;
    createPayload["layerId"] = QString::number(layerId);
    createPayload["name"] = layerName;
    createPayload["layerType"] = layerType;
    commands.append(makeUndoCommand(QStringLiteral("layer.create"), createPayload));

    const int offsetX = layerSnapshot.value("offsetX").toInt();
    const int offsetY = layerSnapshot.value("offsetY").toInt();
    if (offsetX != 0 || offsetY != 0) {
        QJsonObject offsetPayload;
        offsetPayload["layerId"] = QString::number(layerId);
        offsetPayload["dx"] = offsetX;
        offsetPayload["dy"] = offsetY;
        commands.append(makeUndoCommand(QStringLiteral("layer.offset"), offsetPayload));
    }

    const bool visible = layerSnapshot.contains("visible") ? layerSnapshot.value("visible").toBool() : true;
    if (!visible) {
        QJsonObject visibilityPayload;
        visibilityPayload["layerId"] = QString::number(layerId);
        visibilityPayload["visible"] = visible;
        commands.append(makeUndoCommand(QStringLiteral("layer.visibility"), visibilityPayload));
    }

    if (layerType == QStringLiteral("pixel")) {
        const QString imageBase64 = layerSnapshot.value("imagePngBase64").toString();
        if (!imageBase64.isEmpty()) {
            QJsonObject bitmapPayload;
            bitmapPayload["layerId"] = QString::number(layerId);
            bitmapPayload["imagePngBase64"] = imageBase64;
            commands.append(makeUndoCommand(QStringLiteral("layer.bitmap.replace"), bitmapPayload));
        }
    } else if (layerType == QStringLiteral("object")) {
        const QJsonArray objectsArray = layerSnapshot.value("objects").toArray();
        for (const QJsonValue& value : objectsArray) {
            const QJsonObject objectJson = value.toObject();
            QJsonObject payload;
            payload["layerId"] = QString::number(layerId);
            payload["spriteIndex"] = -1;
            payload["objectId"] = objectJson.value("objectId").toString();
            payload["x"] = objectJson.value("x").toInt();
            payload["y"] = objectJson.value("y").toInt();
            payload["size"] = 5;
            payload["imagePngBase64"] = objectJson.value("spritePngBase64").toString();
            commands.append(makeUndoCommand(QStringLiteral("object.sprite.place"), payload));
        }
    }

    const int stackIndex = layerSnapshot.value("stackIndex").toInt(-1);
    if (stackIndex >= 0) {
        QJsonObject priorityPayload;
        priorityPayload["layerId"] = QString::number(layerId);
        priorityPayload["newIndex"] = stackIndex;
        commands.append(makeUndoCommand(QStringLiteral("layer.priority"), priorityPayload));
    }

    return commands;
}

QRect MainWindow::importedVisibleContentBounds() const
{
    QRect contentBounds;
    bool hasContent = false;

    const auto uniteBounds = [&](const QRect& bounds, const QPoint& offset) {
        if (!bounds.isValid() || bounds.isNull()) {
            return;
        }

        const QRect translated = bounds.translated(offset);
        if (!hasContent) {
            contentBounds = translated;
            hasContent = true;
        } else {
            contentBounds = contentBounds.united(translated);
        }
    };

    for (Layer* layer : layer_manager.getLayers()) {
        if (!layer || !layer->isVisible()) {
            continue;
        }

        if (const auto* objectLayer = dynamic_cast<const ObjectLayer*>(layer)) {
            QStringList objectIds;
            objectIds.reserve(objectLayer->getObjectCount());
            for (const ObjetPlace& object : objectLayer->getObjects()) {
                if (!object.objectId.isEmpty()) {
                    objectIds.append(object.objectId);
                }
            }
            uniteBounds(objectLayer->boundingRectForObjects(objectIds), layer->getOffset());
            continue;
        }

        const QImage sourceImage = layer->getImage().format() == QImage::Format_ARGB32
            ? layer->getImage()
            : layer->getImage().convertToFormat(QImage::Format_ARGB32);

        int minX = sourceImage.width();
        int minY = sourceImage.height();
        int maxX = -1;
        int maxY = -1;

        for (int y = 0; y < sourceImage.height(); ++y) {
            const QRgb* scanLine = reinterpret_cast<const QRgb*>(sourceImage.constScanLine(y));
            for (int x = 0; x < sourceImage.width(); ++x) {
                if (qAlpha(scanLine[x]) == 0) {
                    continue;
                }

                minX = qMin(minX, x);
                minY = qMin(minY, y);
                maxX = qMax(maxX, x);
                maxY = qMax(maxY, y);
            }
        }

        if (maxX >= minX && maxY >= minY) {
            uniteBounds(QRect(QPoint(minX, minY), QPoint(maxX, maxY)), layer->getOffset());
        }
    }

    return hasContent ? contentBounds.normalized() : QRect();
}

QImage MainWindow::renderVisibleBaseImage() const
{
    QImage composite(qMax(1, m_mapWidthPx), qMax(1, m_mapHeightPx), QImage::Format_ARGB32);
    composite.fill(Qt::transparent);

    QPainter painter(&composite);
    for (Layer* layer : layer_manager.getLayers()) {
        if (!layer || !layer->isVisible()) {
            continue;
        }

        painter.drawImage(layer->getOffset(), layer->getImage());
    }

    return composite;
}

QJsonObject MainWindow::buildArchiveDocument() const
{
    QJsonObject project;
    project[QStringLiteral("name")] = m_projectDisplayName.isEmpty() ? windowTitle() : m_projectDisplayName;
    project[QStringLiteral("mapWidthPx")] = m_mapWidthPx;
    project[QStringLiteral("mapHeightPx")] = m_mapHeightPx;
    project[QStringLiteral("scaleMeters")] = m_scaleMeters;
    project[QStringLiteral("scalePixels")] = m_scalePixels;
    project[QStringLiteral("metersPerPixel")] = m_metersPerPixel;

    QJsonArray spriteLibrary;
    for (const QImage& spriteImage : sprites.getSprites()) {
        const QString encoded = encodeImageToBase64Png(spriteImage);
        if (!encoded.isEmpty()) {
            spriteLibrary.append(encoded);
        }
    }

    QJsonArray layersArray;
    for (Layer* layer : layer_manager.getLayers()) {
        if (!layer) {
            continue;
        }

        QJsonObject layerObject;
        layerObject[QStringLiteral("id")] = layer->getId();
        layerObject[QStringLiteral("name")] = layer->getName();
        layerObject[QStringLiteral("type")] = layerTypeToString(layer->getType());
        layerObject[QStringLiteral("visible")] = layer->isVisible();
        layerObject[QStringLiteral("offsetX")] = layer->getOffset().x();
        layerObject[QStringLiteral("offsetY")] = layer->getOffset().y();
        layerObject[QStringLiteral("stackIndex")] = layer_manager.getIdxLayer(layer->getId());

        if (const auto* pixelLayer = dynamic_cast<PixelLayer*>(layer)) {
            layerObject[QStringLiteral("imagePngBase64")] = encodeImageToBase64Png(pixelLayer->getImage());
        } else if (const auto* objectLayer = dynamic_cast<ObjectLayer*>(layer)) {
            QJsonArray objectsArray;
            for (const ObjetPlace& object : objectLayer->getObjects()) {
                QJsonObject objectJson;
                objectJson[QStringLiteral("objectId")] = object.objectId;
                objectJson[QStringLiteral("x")] = object.centre.x();
                objectJson[QStringLiteral("y")] = object.centre.y();
                objectJson[QStringLiteral("spritePngBase64")] = encodeImageToBase64Png(object.sprite);
                objectsArray.append(objectJson);
            }
            layerObject[QStringLiteral("objects")] = objectsArray;
        }

        layersArray.append(layerObject);
    }

    QJsonObject root;
    root[QStringLiteral("format")] = QStringLiteral("rpgmap");
    root[QStringLiteral("version")] = 1;
    root[QStringLiteral("project")] = project;
    root[QStringLiteral("activeLayerId")] = layer_manager.getActiveLayer() ? layer_manager.getActiveLayer()->getId() : -1;
    root[QStringLiteral("spriteLibrary")] = spriteLibrary;
    root[QStringLiteral("layers")] = layersArray;
    return root;
}

bool MainWindow::exportArchiveToFile(const QString& filePath, QString* errorMessage) const
{
    return rpgmap_archive::saveToFile(filePath, buildArchiveDocument(), errorMessage);
}

bool MainWindow::applyArchiveDocument(const QJsonObject& archive, QString* errorMessage)
{
    rpgmap_archive::Metadata metadata;
    if (!rpgmap_archive::extractMetadata(archive, &metadata, errorMessage)) {
        return false;
    }

    if (metadata.mapWidthPx != m_mapWidthPx || metadata.mapHeightPx != m_mapHeightPx
        || metadata.scaleMeters != m_scaleMeters || metadata.scalePixels != m_scalePixels) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("La géométrie du projet importé ne correspond pas au projet actuellement ouvert.");
        }
        return false;
    }

    if (m_projectDisplayName.trimmed().isEmpty()) {
        m_projectDisplayName = metadata.projectName;
    }
    clearObjectSelection();
    layer_manager.clearAllLayers();
    updateLayerDisplay();
    update();

    const QJsonArray spriteLibrary = archive.value(QStringLiteral("spriteLibrary")).toArray();
    QVector<QImage> spritesToSync;
    spritesToSync.reserve(spriteLibrary.size());
    for (const QJsonValue& spriteValue : spriteLibrary) {
        const QImage spriteImage = decodeImageFromBase64Png(spriteValue.toString());
        if (spriteImage.isNull()) {
            continue;
        }
        if (sprites.addSpriteImage(spriteImage)) {
            spritesToSync.append(spriteImage);
        }
    }
    reloadSpriteWindow();
    if (!spritesToSync.isEmpty()) {
        sendProjectSpritesSync(spritesToSync);
    }

    struct ArchiveLayerRestoreEntry {
        QJsonObject json;
        int stackIndex = 0;
        int originalIndex = 0;
    };

    QVector<ArchiveLayerRestoreEntry> layerEntries;
    const QJsonArray layersArray = archive.value(QStringLiteral("layers")).toArray();
    layerEntries.reserve(layersArray.size());
    for (int i = 0; i < layersArray.size(); ++i) {
        const QJsonObject layerObject = layersArray.at(i).toObject();
        ArchiveLayerRestoreEntry entry;
        entry.json = layerObject;
        entry.stackIndex = layerObject.value(QStringLiteral("stackIndex")).toInt(i);
        entry.originalIndex = i;
        layerEntries.append(entry);
    }

    std::sort(layerEntries.begin(), layerEntries.end(), [](const ArchiveLayerRestoreEntry& lhs,
                                                           const ArchiveLayerRestoreEntry& rhs) {
        if (lhs.stackIndex != rhs.stackIndex) {
            return lhs.stackIndex < rhs.stackIndex;
        }
        return lhs.originalIndex < rhs.originalIndex;
    });

    for (const ArchiveLayerRestoreEntry& entry : std::as_const(layerEntries)) {
        const QJsonObject layerObject = entry.json;
        const int layerId = layerObject.value(QStringLiteral("id")).toInt(-1);
        const QString layerName = layerObject.value(QStringLiteral("name")).toString();
        const LayerType layerType = stringToLayerType(layerObject.value(QStringLiteral("type")).toString());
        if (layerId < 0 || layerType == LayerType::unknown) {
            continue;
        }

        Layer* createdLayer = layer_manager.createLayerWithId(layerType, layerId, layerName, m_mapWidthPx, m_mapHeightPx);
        if (!createdLayer) {
            continue;
        }

        sendMsgLayerCreationSuppr(QStringLiteral("create"), layerId, createdLayer->getName(), layerType);

        const QPoint layerOffset(layerObject.value(QStringLiteral("offsetX")).toInt(),
                                 layerObject.value(QStringLiteral("offsetY")).toInt());
        createdLayer->setOffset(layerOffset);
        if (!layerOffset.isNull()) {
            sendMsgLayerOffset(layerId, layerOffset.x(), layerOffset.y());
        }

        const bool visible = layerObject.value(QStringLiteral("visible")).toBool(true);
        if (createdLayer->isVisible() != visible) {
            layer_manager.toggleLayerVisibility(layerId);
        }
        sendLayerVisibility(layerId, visible);

        if (auto* pixelLayer = dynamic_cast<PixelLayer*>(createdLayer)) {
            const QImage image = decodeImageFromBase64Png(layerObject.value(QStringLiteral("imagePngBase64")).toString());
            if (!image.isNull()) {
                pixelLayer->setImage(image.convertToFormat(QImage::Format_ARGB32));
                sendLayerBitmapReplace(layerId, pixelLayer->getImage());
            }
        } else if (auto* objectLayer = dynamic_cast<ObjectLayer*>(createdLayer)) {
            const QJsonArray objectsArray = layerObject.value(QStringLiteral("objects")).toArray();
            for (const QJsonValue& objectValue : objectsArray) {
                const QJsonObject objectJson = objectValue.toObject();
                const QImage spriteImage = decodeImageFromBase64Png(objectJson.value(QStringLiteral("spritePngBase64")).toString());
                if (spriteImage.isNull()) {
                    continue;
                }

                const QPoint worldPos(objectJson.value(QStringLiteral("x")).toInt(),
                                      objectJson.value(QStringLiteral("y")).toInt());
                const QString objectId = objectJson.value(QStringLiteral("objectId")).toString();
                objectLayer->placeSpriteImageAt(spriteImage, worldPos, 5, objectId);
                sendSpritePlacementImage(layerId, spriteImage, worldPos, objectId);
            }
        }
    }

    if (layer_manager.getLayers().isEmpty()) {
        Layer* defaultLayer = layer_manager.createPixelLayer(QStringLiteral("Pixel Layer 0"), m_mapWidthPx, m_mapHeightPx);
        sendMsgLayerCreationSuppr(QStringLiteral("create"), defaultLayer->getId(), defaultLayer->getName(), defaultLayer->getType());
    }

    for (int expectedIndex = 0; expectedIndex < layerEntries.size(); ++expectedIndex) {
        const QJsonObject layerObject = layerEntries.at(expectedIndex).json;
        const int layerId = layerObject.value(QStringLiteral("id")).toInt(-1);
        if (layerId < 0) {
            continue;
        }

        const int currentIndex = layer_manager.getIdxLayer(layerId);
        if (currentIndex >= 0 && currentIndex != expectedIndex) {
            layer_manager.moveLayerToIdx(layerId, expectedIndex);
        }
        sendMsgLayerPriority(layerId, expectedIndex);
    }

    const int activeLayerId = archive.value(QStringLiteral("activeLayerId")).toInt(-1);
    if (layer_manager.getLayer(activeLayerId)) {
        layer_manager.setActiveLayer(activeLayerId);
    }

    updateLayerDisplay();

    const QRect visibleBounds = importedVisibleContentBounds();
    if (visibleBounds.isValid() && !visibleBounds.isNull()) {
        centerOn(visibleBounds.center());
    }

    refreshMinimap();
    update();
    repaint();
    return true;
}

void MainWindow::promptExportImage()
{
    QString defaultName = defaultProjectFileStem(m_projectDisplayName.isEmpty() ? windowTitle() : m_projectDisplayName);
    QString filePath = QFileDialog::getSaveFileName(
        this,
        QStringLiteral("Exporter l'image du projet"),
        defaultName + QStringLiteral(".png"),
        QStringLiteral("Images (*.png *.jpg *.jpeg *.bmp)"));

    if (filePath.isEmpty()) {
        return;
    }

    QFileInfo info(filePath);
    if (info.suffix().isEmpty()) {
        filePath += QStringLiteral(".png");
    }

    const QImage rendered = renderVisibleBaseImage();
    if (rendered.save(filePath)) {
        QMessageBox::information(this, QStringLiteral("Export"), QStringLiteral("Image exportée avec succès."));
    } else {
        QMessageBox::warning(this, QStringLiteral("Export"), QStringLiteral("Impossible d'exporter l'image."));
    }
}

void MainWindow::promptExportArchive()
{
    QString defaultName = defaultProjectFileStem(m_projectDisplayName.isEmpty() ? windowTitle() : m_projectDisplayName);
    QString filePath = QFileDialog::getSaveFileName(
        this,
        QStringLiteral("Exporter le projet"),
        defaultName + QStringLiteral(".rpgmap"),
        QStringLiteral("Projet RPG Map (*.rpgmap)"));

    if (filePath.isEmpty()) {
        return;
    }

    QString errorMessage;
    if (exportArchiveToFile(filePath, &errorMessage)) {
        QMessageBox::information(this, QStringLiteral("Export"), QStringLiteral("Projet exporté au format .rpgmap."));
    } else {
        QMessageBox::warning(this, QStringLiteral("Export"), errorMessage.isEmpty() ? QStringLiteral("Impossible d'exporter le projet.") : errorMessage);
    }
}

// ============================================================================
// Sélecteur de sprites et helpers de conversion écran/carte
// ============================================================================

void MainWindow::reloadSpriteWindow()
{
    if (!m_spriteSelector) {
        return;
    }

    m_spriteSelector->clear_sprites();
    for (const QImage& sprite : sprites.getSprites()) {
        m_spriteSelector->add_sprite(sprite);
    }

    m_spriteSelector->setSelectedSprites(sprites.getSelectedIndices());
}

int MainWindow::chooseRandomSelectedSpriteIndex() const
{
    return sprites.getRandomSelectedIndex();
}

qreal MainWindow::computeSpritePlacementSpacing(int spriteIndex) const
{
    const QImage spriteImage = sprites.getSprite(spriteIndex);
    const qreal scale = static_cast<qreal>(qMax(1, ui->sliderTaille->value())) / 5.0;

    if (spriteImage.isNull()) {
        return qMax<qreal>(1.0, scale * qMax<qreal>(1.0, sprites.getEspacement()));
    }

    const qreal scaledWidth = qMax<qreal>(1.0, spriteImage.width() * scale);
    return qMax<qreal>(1.0, scaledWidth * qMax<qreal>(0.05, sprites.getEspacement()));
}

QPoint MainWindow::clampWorldToMap(const QPoint& worldPos) const
{
    return QPoint(
        qBound(0, worldPos.x(), getMapWidth() - 1),
        qBound(0, worldPos.y(), getMapHeight() - 1)
    );
}

QPoint MainWindow::screenToClampedWorldInMap(const QPoint& screenPos) const
{
    const QPoint posSurViewport = screenPos - QPoint(m_offsetX, m_offsetY);
    return clampWorldToMap(screenToWorld(posSurViewport));
}

QPoint MainWindow::defaultSpriteDropWorldPos() const
{
    const QPoint localCursor = mapFromGlobal(QCursor::pos());
    if (isInMapViewport(localCursor)) {
        return screenToClampedWorldInMap(localCursor);
    }

    const QPoint viewportCenter((width() - m_offsetX) / 2, (height() - m_offsetY) / 2);
    return clampWorldToMap(screenToWorld(viewportCenter));
}

// ============================================================================
// Helpers sur les couches objet et la couche active
// ============================================================================

ObjectLayer* MainWindow::selectedObjectLayer()
{
    if (m_selectedObjectLayerId < 0) {
        return nullptr;
    }

    return dynamic_cast<ObjectLayer*>(layer_manager.getLayer(m_selectedObjectLayerId));
}

ObjectLayer* MainWindow::currentEditableObjectLayer(bool preferSelectedLayer)
{
    if (preferSelectedLayer) {
        if (auto* selectedLayer = selectedObjectLayer()) {
            return selectedLayer;
        }
    }

    if (auto* activeObjectLayer = dynamic_cast<ObjectLayer*>(layer_manager.getActiveLayer())) {
        return activeObjectLayer;
    }

    for (Layer* layer : layer_manager.getLayers()) {
        if (auto* objectLayer = dynamic_cast<ObjectLayer*>(layer)) {
            layer_manager.setActiveLayer(objectLayer->getId());
            return objectLayer;
        }
    }

    return nullptr;
}

ObjectLayer* MainWindow::ensureActiveObjectLayer()
{
    if (auto* objectLayer = dynamic_cast<ObjectLayer*>(layer_manager.getActiveLayer())) {
        return objectLayer;
    }

    if (auto* objectLayer = selectedObjectLayer()) {
        layer_manager.setActiveLayer(objectLayer->getId());
        updateLayerDisplay();
        return objectLayer;
    }

    for (Layer* layer : layer_manager.getLayers()) {
        if (auto* objectLayer = dynamic_cast<ObjectLayer*>(layer)) {
            layer_manager.setActiveLayer(objectLayer->getId());
            updateLayerDisplay();
            return objectLayer;
        }
    }

    ObjectLayer* objectLayer = layer_manager.createObjectLayer(&sprites, "", getMapWidth(), getMapHeight());
    updateLayerDisplay();
    sendMsgLayerCreationSuppr("create", objectLayer->getId(), objectLayer->getName(), LayerType::Object);
    return objectLayer;
}

PixelLayer* MainWindow::ensureActivePixelLayer()
{
    if (auto* pixelLayer = dynamic_cast<PixelLayer*>(layer_manager.getActiveLayer())) {
        return pixelLayer;
    }

    for (Layer* layer : layer_manager.getLayers()) {
        if (auto* pixelLayer = dynamic_cast<PixelLayer*>(layer)) {
            layer_manager.setActiveLayer(pixelLayer->getId());
            return pixelLayer;
        }
    }

    PixelLayer* pixelLayer = layer_manager.createPixelLayer("", getMapWidth(), getMapHeight());
    updateLayerDisplay();
    sendMsgLayerCreationSuppr("create", pixelLayer->getId(), pixelLayer->getName(), LayerType::Pixel);
    return pixelLayer;
}

// ============================================================================
// Géométrie de sélection et dessin de formes
// ============================================================================

QRect MainWindow::selectionRectFromPoints(const QPoint& a, const QPoint& b) const
{
    QRect rect(a, b);
    rect = rect.normalized();
    if (rect.width() == 0) {
        rect.setWidth(1);
    }
    if (rect.height() == 0) {
        rect.setHeight(1);
    }
    return rect;
}

QRect MainWindow::currentShapeRectWorld() const
{
    return selectionRectFromPoints(m_shapeAnchorWorld, m_shapeCurrentWorld);
}

QVector<QPoint> MainWindow::buildShapeStrokePoints(const QRect& worldRect) const
{
    QVector<QPoint> points;
    const QRect rect = worldRect.normalized();
    if (!rect.isValid()) {
        return points;
    }

    const int left = rect.left();
    const int right = rect.right();
    const int top = rect.top();
    const int bottom = rect.bottom();
    const int centerX = rect.center().x();
    const int centerY = rect.center().y();

    switch (m_shapeDrawMode) {
    case ShapeDrawMode::Rectangle:
        appendLinePoints(points, QPoint(left, top), QPoint(right, top));
        appendLinePoints(points, QPoint(right, top), QPoint(right, bottom));
        appendLinePoints(points, QPoint(right, bottom), QPoint(left, bottom));
        appendLinePoints(points, QPoint(left, bottom), QPoint(left, top));
        break;

    case ShapeDrawMode::Diamond:
        appendLinePoints(points, QPoint(centerX, top), QPoint(right, centerY));
        appendLinePoints(points, QPoint(right, centerY), QPoint(centerX, bottom));
        appendLinePoints(points, QPoint(centerX, bottom), QPoint(left, centerY));
        appendLinePoints(points, QPoint(left, centerY), QPoint(centerX, top));
        break;

    case ShapeDrawMode::Circle: {
        const double rx = qMax(0.5, rect.width() / 2.0);
        const double ry = qMax(0.5, rect.height() / 2.0);
        const QPointF center = rect.center();
        const int steps = qMax(24, qRound(SHAPE_PI * (rx + ry)));
        for (int i = 0; i <= steps; ++i) {
            const double angle = (2.0 * SHAPE_PI * i) / static_cast<double>(steps);
            const int x = qRound(center.x() + rx * std::cos(angle));
            const int y = qRound(center.y() + ry * std::sin(angle));
            appendUniquePoint(points, QPoint(x, y));
        }
        break;
    }

    case ShapeDrawMode::None:
    default:
        break;
    }

    return points;
}

void MainWindow::drawShapePreview(QPainter& painter) const
{
    if (!m_isDraggingShape || m_shapeDrawMode == ShapeDrawMode::None) {
        return;
    }

    QColor previewColor(255, 255, 255, 220);
    if (auto* brosse = dynamic_cast<outilbrosse*>(toolManager.getActiveTool())) {
        previewColor = brosse->getCouleur();
        previewColor.setAlpha(220);
    }

    QPen previewPen(previewColor, 2.0 / m_zoom);
    previewPen.setCosmetic(false);
    painter.setPen(previewPen);
    painter.setBrush(Qt::NoBrush);

    const QRect rect = currentShapeRectWorld().normalized();
    switch (m_shapeDrawMode) {
    case ShapeDrawMode::Circle:
        painter.drawEllipse(rect);
        break;
    case ShapeDrawMode::Rectangle:
        painter.drawRect(rect);
        break;
    case ShapeDrawMode::Diamond: {
        QPolygon diamond;
        diamond << QPoint(rect.center().x(), rect.top())
                << QPoint(rect.right(), rect.center().y())
                << QPoint(rect.center().x(), rect.bottom())
                << QPoint(rect.left(), rect.center().y());
        painter.drawPolygon(diamond);
        break;
    }
    case ShapeDrawMode::None:
    default:
        break;
    }
}

bool MainWindow::isShapeDrawingActive() const
{
    return m_interactionMode == InteractionMode::Brush
        && m_shapeDrawMode != ShapeDrawMode::None
        && m_selectedSpritePlacementIndex < 0
        && dynamic_cast<PixelLayer*>(layer_manager.getActiveLayer()) != nullptr;
}

// ============================================================================
// Sélection, déplacement et suppression d'objets
// ============================================================================

void MainWindow::refreshSelectionBoundsFromObjects()
{
    auto* objectLayer = selectedObjectLayer();
    if (!objectLayer || m_selectedObjectIds.isEmpty()) {
        return;
    }

    const QRect bounds = objectLayer->boundingRectForObjects(m_selectedObjectIds);
    if (bounds.isValid() && !bounds.isNull()) {
        m_objectSelectionRectWorld = bounds.adjusted(-6, -6, 6, 6);
    }
}

void MainWindow::clearObjectSelection(bool clearRectangle)
{
    m_selectedObjectIds.clear();
    m_selectedObjectLayerId = -1;
    m_isSelectingObjects = false;
    m_isMovingSelectedObjects = false;
    m_accumulatedMoveDelta = QPoint();
    if (clearRectangle) {
        m_objectSelectionRectWorld = QRect();
    }
}

bool MainWindow::startObjectSelection(const QPoint& screenPos)
{
    if (!isInMapViewport(screenPos)) {
        return false;
    }

    auto* objectLayer = currentEditableObjectLayer(false);
    if (!objectLayer) {
        return false;
    }

    m_isSelectingObjects = true;
    m_selectionAnchorScreen = screenPos;
    m_selectionCurrentScreen = screenPos;
    m_selectionAnchorWorld = screenToClampedWorldInMap(screenPos);
    m_objectSelectionRectWorld = selectionRectFromPoints(m_selectionAnchorWorld, m_selectionAnchorWorld);
    m_selectedObjectIds.clear();
    m_selectedObjectLayerId = objectLayer->getId();
    layer_manager.setActiveLayer(objectLayer->getId());
    updateLayerDisplay();
    update();
    return true;
}

void MainWindow::updateObjectSelection(const QPoint& screenPos)
{
    if (!m_isSelectingObjects || !isInMapViewport(screenPos)) {
        return;
    }

    m_selectionCurrentScreen = screenPos;
    const QPoint currentWorld = screenToClampedWorldInMap(screenPos);
    m_objectSelectionRectWorld = selectionRectFromPoints(m_selectionAnchorWorld, currentWorld);
    update();
}

void MainWindow::finishObjectSelection()
{
    if (!m_isSelectingObjects) {
        return;
    }

    m_isSelectingObjects = false;

    auto* objectLayer = selectedObjectLayer();
    if (!objectLayer) {
        update();
        return;
    }

    const bool isClick = (m_selectionCurrentScreen - m_selectionAnchorScreen).manhattanLength()
        < QApplication::startDragDistance();

    if (isClick) {
        const QString clickedObjectId = objectLayer->objectIdAt(m_selectionAnchorWorld);
        if (clickedObjectId.isEmpty()) {
            clearObjectSelection();
        } else {
            m_selectedObjectIds = {clickedObjectId};
            refreshSelectionBoundsFromObjects();
        }
        update();
        return;
    }

    m_selectedObjectIds = objectLayer->objectIdsInRect(m_objectSelectionRectWorld);
    if (m_selectedObjectIds.isEmpty()) {
        clearObjectSelection();
    } else {
        refreshSelectionBoundsFromObjects();
    }

    update();
}

bool MainWindow::toggleObjectSelectionAt(const QPoint& screenPos)
{
    if (!isInMapViewport(screenPos)) {
        return false;
    }

    auto* objectLayer = currentEditableObjectLayer(false);
    if (!objectLayer) {
        return false;
    }

    const QString objectId = objectLayer->objectIdAt(screenToClampedWorldInMap(screenPos));
    if (objectId.isEmpty()) {
        return false;
    }

    if (m_selectedObjectLayerId != -1 && m_selectedObjectLayerId != objectLayer->getId()) {
        clearObjectSelection();
    }

    m_selectedObjectLayerId = objectLayer->getId();
    layer_manager.setActiveLayer(objectLayer->getId());
    updateLayerDisplay();

    const int index = m_selectedObjectIds.indexOf(objectId);
    if (index >= 0) {
        m_selectedObjectIds.removeAt(index);
    } else {
        m_selectedObjectIds.append(objectId);
    }

    if (m_selectedObjectIds.isEmpty()) {
        clearObjectSelection();
    } else {
        refreshSelectionBoundsFromObjects();
    }

    update();
    return true;
}

bool MainWindow::startSelectedObjectsMove(const QPoint& screenPos)
{
    if (!isInMapViewport(screenPos) || m_selectedObjectIds.isEmpty()) {
        return false;
    }

    auto* objectLayer = selectedObjectLayer();
    if (!objectLayer) {
        return false;
    }

    const QPoint worldPos = screenToClampedWorldInMap(screenPos);
    QRect moveZone = m_objectSelectionRectWorld.normalized();
    const QRect objectBounds = objectLayer->boundingRectForObjects(m_selectedObjectIds);
    if (moveZone.isNull() || !moveZone.isValid()) {
        moveZone = objectBounds;
    }

    if (!moveZone.contains(worldPos) && !objectBounds.contains(worldPos)) {
        return false;
    }

    beginUndoTransaction();
    m_isMovingSelectedObjects = true;
    m_lastMoveWorld = worldPos;
    m_accumulatedMoveDelta = QPoint();
    refreshCursorForPosition(screenPos);
    return true;
}

void MainWindow::updateSelectedObjectsMove(const QPoint& screenPos)
{
    if (!m_isMovingSelectedObjects || !isInMapViewport(screenPos)) {
        return;
    }

    auto* objectLayer = selectedObjectLayer();
    if (!objectLayer) {
        return;
    }

    const QPoint worldPos = screenToClampedWorldInMap(screenPos);
    const QPoint delta = worldPos - m_lastMoveWorld;
    if (delta.isNull()) {
        return;
    }

    if (objectLayer->moveObjectsBy(m_selectedObjectIds, delta)) {
        m_lastMoveWorld = worldPos;
        m_accumulatedMoveDelta += delta;
        if (m_objectSelectionRectWorld.isValid() && !m_objectSelectionRectWorld.isNull()) {
            m_objectSelectionRectWorld.translate(delta);
        } else {
            refreshSelectionBoundsFromObjects();
        }
        update();
    }
}

void MainWindow::finishSelectedObjectsMove()
{
    if (!m_isMovingSelectedObjects) {
        return;
    }

    m_isMovingSelectedObjects = false;

    auto* objectLayer = selectedObjectLayer();
    if (objectLayer && !m_accumulatedMoveDelta.isNull() && !m_selectedObjectIds.isEmpty()) {
        sendObjectMove(objectLayer->getId(), m_selectedObjectIds, m_accumulatedMoveDelta);
    }

    m_accumulatedMoveDelta = QPoint();
    refreshSelectionBoundsFromObjects();
    update();
    endUndoTransaction();
}

// ============================================================================
// Placement de sprites et synchronisation des objets via le réseau
// ============================================================================

bool MainWindow::placeSpriteOnMap(int spriteIndex, const QPoint& worldPos)
{
    ObjectLayer* objectLayer = ensureActiveObjectLayer();
    if (!objectLayer) {
        return false;
    }

    const QPoint clampedPos = clampWorldToMap(worldPos);
    const int spriteSize = qMax(1, ui->sliderTaille->value());
    const QString objectId = QUuid::createUuid().toString(QUuid::WithoutBraces);

    if (!objectLayer->placeSpriteAt(spriteIndex, clampedPos, spriteSize, objectId)) {
        return false;
    }

    m_selectedSpritePlacementIndex = spriteIndex;
    updateLayerDisplay();
    update();
    refreshMinimap();
    sendSpritePlacement(objectLayer->getId(), spriteIndex, clampedPos, spriteSize, objectId);
    return true;
}

void MainWindow::sendSpritePlacement(int layerId, int spriteIndex, const QPoint& worldPos, int penWidth, const QString& objectId)
{
    if (!m_ws || !m_ws->isValid()) {
        return;
    }

    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);
    payload["spriteIndex"] = spriteIndex;
    payload["objectId"] = objectId;
    payload["x"] = worldPos.x();
    payload["y"] = worldPos.y();
    payload["size"] = penWidth;

    const QImage spriteImage = sprites.getSprite(spriteIndex);
    if (!spriteImage.isNull()) {
        QByteArray pngBytes;
        QBuffer buffer(&pngBytes);
        buffer.open(QIODevice::WriteOnly);
        spriteImage.save(&buffer, "PNG");
        payload["imagePngBase64"] = QString::fromLatin1(pngBytes.toBase64());
    }

    QJsonArray undoCommands;
    QJsonObject undoPayload;
    undoPayload["layerId"] = QString::number(layerId);
    undoPayload["objectIds"] = QJsonArray{objectId};
    undoCommands.append(makeUndoCommand(QStringLiteral("object.selection.delete"), undoPayload));
    attachUndoMetadata(payload, undoCommands);

    QJsonObject message;
    message["type"] = "req.object.sprite.place";
    message["payload"] = payload;

    m_ws->sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
}

void MainWindow::receiveSpritePlacement(const QVariantMap& rawPayload)
{
    if (rawPayload.isEmpty()) {
        return;
    }

    QVariantMap spriteData = rawPayload;
    if (spriteData.contains("sprite") && spriteData["sprite"].canConvert<QVariantMap>()) {
        spriteData = spriteData["sprite"].toMap();
    }

    const int layerId = spriteData.value("layerId").toString().toInt();
    const int spriteIndex = spriteData.value("spriteIndex", -1).toInt();
    const int x = spriteData.value("x").toInt();
    const int y = spriteData.value("y").toInt();
    const int size = qMax(1, spriteData.value("size", 5).toInt());
    const QString imageBase64 = spriteData.value("imagePngBase64").toString();
    QString objectId = spriteData.value("objectId").toString();
    const qulonglong serverSeq = spriteData.value("serverSeq").toULongLong();

    auto* objectLayer = dynamic_cast<ObjectLayer*>(layer_manager.getLayer(layerId));
    if (!objectLayer) {
        return;
    }

    if (objectId.isEmpty() && serverSeq > 0) {
        objectId = QStringLiteral("legacy-%1-%2").arg(layerId).arg(serverSeq);
    }

    const QPoint targetPos = clampWorldToMap(QPoint(x, y));

    bool placed = false;
    if (!imageBase64.isEmpty()) {
        const QByteArray pngBytes = QByteArray::fromBase64(imageBase64.toLatin1());
        QImage image;
        image.loadFromData(pngBytes, "PNG");
        placed = objectLayer->placeSpriteImageAt(image, targetPos, size, objectId);
    }

    if (!placed && spriteIndex >= 0) {
        placed = objectLayer->placeSpriteAt(spriteIndex, targetPos, size, objectId);
    }

    if (placed) {
        markVisualStateDirty(false);
    }
}

void MainWindow::sendObjectMove(int layerId, const QStringList& objectIds, const QPoint& delta)
{
    if (!m_ws || !m_ws->isValid() || objectIds.isEmpty() || delta.isNull()) {
        return;
    }

    QJsonArray idsArray;
    for (const QString& objectId : objectIds) {
        idsArray.append(objectId);
    }

    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);
    payload["objectIds"] = idsArray;
    payload["dx"] = delta.x();
    payload["dy"] = delta.y();

    QJsonArray undoCommands;
    QJsonObject undoPayload;
    undoPayload["layerId"] = QString::number(layerId);
    undoPayload["objectIds"] = idsArray;
    undoPayload["dx"] = -delta.x();
    undoPayload["dy"] = -delta.y();
    undoCommands.append(makeUndoCommand(QStringLiteral("object.selection.move"), undoPayload));
    attachUndoMetadata(payload, undoCommands);

    QJsonObject message;
    message["type"] = "req.object.selection.move";
    message["payload"] = payload;

    m_ws->sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
}

void MainWindow::receiveObjectMove(const QVariantMap& rawPayload)
{
    if (rawPayload.isEmpty()) {
        return;
    }

    QVariantMap moveData = rawPayload;
    if (moveData.contains("move") && moveData["move"].canConvert<QVariantMap>()) {
        moveData = moveData["move"].toMap();
    }

    const int layerId = moveData.value("layerId").toString().toInt();
    auto* objectLayer = dynamic_cast<ObjectLayer*>(layer_manager.getLayer(layerId));
    if (!objectLayer) {
        return;
    }

    QStringList objectIds;
    const QVariantList idsList = moveData.value("objectIds").toList();
    for (const QVariant& idValue : idsList) {
        const QString objectId = idValue.toString();
        if (!objectId.isEmpty()) {
            objectIds.append(objectId);
        }
    }

    const QPoint delta(moveData.value("dx").toInt(), moveData.value("dy").toInt());
    if (objectIds.isEmpty() || delta.isNull()) {
        return;
    }

    if (objectLayer->moveObjectsBy(objectIds, delta)) {
        if (layerId == m_selectedObjectLayerId) {
            refreshSelectionBoundsFromObjects();
        }
        markVisualStateDirty(false);
    }
}

void MainWindow::sendObjectDelete(int layerId, const QStringList& objectIds, const QJsonArray& deletedObjects)
{
    if (!m_ws || !m_ws->isValid() || objectIds.isEmpty()) {
        return;
    }

    QJsonArray idsArray;
    for (const QString& objectId : objectIds) {
        if (!objectId.isEmpty()) {
            idsArray.append(objectId);
        }
    }

    if (idsArray.isEmpty()) {
        return;
    }

    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);
    payload["objectIds"] = idsArray;
    attachUndoMetadata(payload, deletedObjects);

    QJsonObject message;
    message["type"] = "req.object.selection.delete";
    message["payload"] = payload;

    m_ws->sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
}

void MainWindow::receiveObjectDelete(const QVariantMap& rawPayload)
{
    if (rawPayload.isEmpty()) {
        return;
    }

    QVariantMap deleteData = rawPayload;
    if (deleteData.contains("deletion") && deleteData["deletion"].canConvert<QVariantMap>()) {
        deleteData = deleteData["deletion"].toMap();
    }

    const int layerId = deleteData.value("layerId").toString().toInt();
    auto* objectLayer = dynamic_cast<ObjectLayer*>(layer_manager.getLayer(layerId));
    if (!objectLayer) {
        return;
    }

    QStringList objectIds;
    const QVariantList idsList = deleteData.value("objectIds").toList();
    for (const QVariant& idValue : idsList) {
        const QString objectId = idValue.toString();
        if (!objectId.isEmpty()) {
            objectIds.append(objectId);
        }
    }

    if (objectIds.isEmpty()) {
        return;
    }

    if (!objectLayer->removeObjectsByIds(objectIds)) {
        return;
    }

    if (layerId == m_selectedObjectLayerId) {
        const QSet<QString> deletedSet(objectIds.begin(), objectIds.end());
        QStringList remainingSelection;
        remainingSelection.reserve(m_selectedObjectIds.size());
        for (const QString& objectId : std::as_const(m_selectedObjectIds)) {
            if (!deletedSet.contains(objectId)) {
                remainingSelection.append(objectId);
            }
        }

        m_selectedObjectIds = remainingSelection;
        if (m_selectedObjectIds.isEmpty()) {
            clearObjectSelection();
        } else {
            refreshSelectionBoundsFromObjects();
        }
    }

    markVisualStateDirty(false);
}

void MainWindow::deleteSelectedObjects()
{
    auto* objectLayer = selectedObjectLayer();
    if (!objectLayer || m_selectedObjectIds.isEmpty()) {
        return;
    }

    const QStringList objectIdsToDelete = m_selectedObjectIds;
    const QVector<ObjetPlace> deletedObjects = snapshotObjectsByIds(objectLayer, objectIdsToDelete);
    if (!objectLayer->removeObjectsByIds(objectIdsToDelete)) {
        return;
    }

    const int layerId = objectLayer->getId();
    clearObjectSelection();
    updateLayerDisplay();
    update();
    refreshMinimap();
    sendObjectDelete(layerId, objectIdsToDelete, buildRestoreCommandsForObjects(layerId, deletedObjects));
}

bool MainWindow::sendSpritePlacementImage(int layerId, const QImage& spriteImage, const QPoint& worldPos, const QString& objectId)
{
    if (!m_ws || !m_ws->isValid() || spriteImage.isNull()) {
        return false;
    }

    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);
    payload["spriteIndex"] = -1;
    payload["objectId"] = objectId;
    payload["x"] = worldPos.x();
    payload["y"] = worldPos.y();
    payload["size"] = 5;

    QByteArray pngBytes;
    QBuffer buffer(&pngBytes);
    buffer.open(QIODevice::WriteOnly);
    spriteImage.save(&buffer, "PNG");
    payload["imagePngBase64"] = QString::fromLatin1(pngBytes.toBase64());

    QJsonArray undoCommands;
    QJsonObject undoPayload;
    undoPayload["layerId"] = QString::number(layerId);
    undoPayload["objectIds"] = QJsonArray{objectId};
    undoCommands.append(makeUndoCommand(QStringLiteral("object.selection.delete"), undoPayload));
    attachUndoMetadata(payload, undoCommands);

    QJsonObject message;
    message["type"] = "req.object.sprite.place";
    message["payload"] = payload;

    m_ws->sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
    return true;
}

void MainWindow::sendLayerBitmapReplace(int layerId, const QImage& image, const QImage& previousImage)
{
    if (!m_ws || !m_ws->isValid() || image.isNull()) {
        return;
    }

    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);
    payload["imagePngBase64"] = encodeImageToBase64Png(image);

    QJsonArray undoCommands;
    if (!previousImage.isNull()) {
        QJsonObject undoPayload;
        undoPayload["layerId"] = QString::number(layerId);
        undoPayload["imagePngBase64"] = encodeImageToBase64Png(previousImage);
        undoCommands.append(makeUndoCommand(QStringLiteral("layer.bitmap.replace"), undoPayload));
    }
    attachUndoMetadata(payload, undoCommands);

    QJsonObject message;
    message["type"] = "req.layer.bitmap.replace";
    message["payload"] = payload;
    m_ws->sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
}

void MainWindow::receiveLayerBitmapReplace(const QVariantMap& rawPayload)
{
    const QVariantMap payload = rawPayload.contains("bitmap") && rawPayload.value("bitmap").canConvert<QVariantMap>()
        ? rawPayload.value("bitmap").toMap()
        : rawPayload;

    const int layerId = payload.value("layerId").toString().toInt();
    auto* pixelLayer = dynamic_cast<PixelLayer*>(layer_manager.getLayer(layerId));
    if (!pixelLayer) {
        return;
    }

    const QImage image = decodeImageFromBase64Png(payload.value("imagePngBase64").toString());
    if (image.isNull()) {
        return;
    }

    pixelLayer->setImage(image.convertToFormat(QImage::Format_ARGB32));
    update();
    refreshMinimap();
}

void MainWindow::sendLayerVisibility(int layerId, bool visible, int oldVisible)
{
    if (!m_ws || !m_ws->isValid()) {
        return;
    }

    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);
    payload["visible"] = visible;

    QJsonArray undoCommands;
    if (oldVisible != -1) {
        QJsonObject undoPayload;
        undoPayload["layerId"] = QString::number(layerId);
        undoPayload["visible"] = (oldVisible != 0);
        undoCommands.append(makeUndoCommand(QStringLiteral("layer.visibility"), undoPayload));
    }
    attachUndoMetadata(payload, undoCommands);

    QJsonObject message;
    message["type"] = "req.layer.visibility";
    message["payload"] = payload;
    m_ws->sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
}

void MainWindow::receiveLayerVisibility(const QVariantMap& rawPayload)
{
    const QVariantMap payload = rawPayload.contains("visibility") && rawPayload.value("visibility").canConvert<QVariantMap>()
        ? rawPayload.value("visibility").toMap()
        : rawPayload;

    const int layerId = payload.value("layerId").toString().toInt();
    Layer* layer = layer_manager.getLayer(layerId);
    if (!layer) {
        return;
    }

    const bool visible = payload.value("visible", true).toBool();
    if (layer->isVisible() != visible) {
        layer_manager.toggleLayerVisibility(layerId);
        updateLayerDisplay();
        update();
    }
}

void MainWindow::sendProjectSpritesSync(const QVector<QImage>& spritesToSync)
{
    if (!m_ws || !m_ws->isValid() || spritesToSync.isEmpty()) {
        return;
    }

    QJsonArray spritesArray;
    for (const QImage& spriteImage : spritesToSync) {
        const QString encoded = encodeImageToBase64Png(spriteImage);
        if (!encoded.isEmpty()) {
            spritesArray.append(encoded);
        }
    }

    if (spritesArray.isEmpty()) {
        return;
    }

    QJsonObject payload;
    payload["sprites"] = spritesArray;

    QJsonObject message;
    message["type"] = "req.project.sprites.sync";
    message["payload"] = payload;
    m_ws->sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
}

void MainWindow::receiveProjectSpritesSync(const QVariantMap& rawPayload)
{
    const QVariantMap payload = rawPayload.contains("library") && rawPayload.value("library").canConvert<QVariantMap>()
        ? rawPayload.value("library").toMap()
        : rawPayload;

    const QVariantList spriteList = payload.value("sprites").toList();
    bool addedAny = false;
    for (const QVariant& spriteValue : spriteList) {
        const QImage spriteImage = decodeImageFromBase64Png(spriteValue.toString());
        if (!spriteImage.isNull()) {
            addedAny = sprites.addSpriteImage(spriteImage) || addedAny;
        }
    }

    if (addedAny) {
        reloadSpriteWindow();
    }
}

// ============================================================================
// Copier/coller et outils d'édition sur les couches objet
// ============================================================================

void MainWindow::copySelectedObjects()
{
    m_copiedObjects.clear();
    m_copyAnchorWorld = QPoint();
    m_pasteCount = 0;

    auto* objectLayer = selectedObjectLayer();
    if (!objectLayer || m_selectedObjectIds.isEmpty()) {
        return;
    }

    const QRect bounds = objectLayer->boundingRectForObjects(m_selectedObjectIds);
    if (!bounds.isValid() || bounds.isNull()) {
        return;
    }

    m_copyAnchorWorld = bounds.center();

    const QSet<QString> selectedSet(m_selectedObjectIds.begin(), m_selectedObjectIds.end());
    for (const ObjetPlace& obj : objectLayer->getObjects()) {
        if (!selectedSet.contains(obj.objectId)) {
            continue;
        }

        CopiedObjectData copied;
        copied.sprite = obj.sprite;
        copied.relativeCenter = obj.centre - m_copyAnchorWorld;
        m_copiedObjects.append(copied);
    }
}

void MainWindow::pasteCopiedObjects()
{
    if (m_copiedObjects.isEmpty()) {
        return;
    }

    beginUndoTransaction();

    ObjectLayer* objectLayer = ensureActiveObjectLayer();
    if (!objectLayer) {
        endUndoTransaction();
        return;
    }

    const QPoint pasteOffset(24 * (m_pasteCount + 1), 24 * (m_pasteCount + 1));

    QPoint baseAnchor;
    if (m_objectSelectionRectWorld.isValid() && !m_objectSelectionRectWorld.isNull()) {
        baseAnchor = m_objectSelectionRectWorld.center();
    }
    else if (isInMapViewport(mapFromGlobal(QCursor::pos()))) {
        baseAnchor = screenToClampedWorldInMap(mapFromGlobal(QCursor::pos()));
    }
    else {
        baseAnchor = defaultSpriteDropWorldPos();
    }

    clearObjectSelection(false);

    QStringList newIds;
    for (const CopiedObjectData& copied : std::as_const(m_copiedObjects)) {
        const QPoint targetPos = clampWorldToMap(baseAnchor + pasteOffset + copied.relativeCenter);
        const QString newObjectId = QUuid::createUuid().toString(QUuid::WithoutBraces);

        const bool placed = objectLayer->placeSpriteImageAt(copied.sprite, targetPos, 5, newObjectId);
        if (!placed) {
            continue;
        }

        sendSpritePlacementImage(objectLayer->getId(), copied.sprite, targetPos, newObjectId);
        newIds.append(newObjectId);
    }

    if (!newIds.isEmpty()) {
        m_selectedObjectLayerId = objectLayer->getId();
        m_selectedObjectIds = newIds;
        refreshSelectionBoundsFromObjects();
        updateLayerDisplay();
        update();
        refreshMinimap();
        ++m_pasteCount;
    }

    endUndoTransaction();
}


void MainWindow::eraseObjectsOnObjectLayer(ObjectLayer* objectLayer, const QPoint& fromWorld, const QPoint& toWorld)
{
    if (!objectLayer) {
        return;
    }

    auto* eraser = dynamic_cast<outilgomme*>(toolManager.getActiveTool());
    if (!eraser) {
        return;
    }

    const QVector<ObjetPlace> beforeObjects = objectLayer->getObjects();
    const QStringList erasedIds = objectLayer->removeObjectsAlongStroke(
        fromWorld,
        toWorld,
        eraser->getTailleCurseur(),
        eraser->getShape()
    );

    if (erasedIds.isEmpty()) {
        return;
    }

    if (objectLayer->getId() == m_selectedObjectLayerId) {
        const QSet<QString> erasedSet(erasedIds.begin(), erasedIds.end());
        QStringList remainingSelection;
        remainingSelection.reserve(m_selectedObjectIds.size());

        for (const QString& objectId : std::as_const(m_selectedObjectIds)) {
            if (!erasedSet.contains(objectId)) {
                remainingSelection.append(objectId);
            }
        }

        m_selectedObjectIds = remainingSelection;
        if (m_selectedObjectIds.isEmpty()) {
            clearObjectSelection();
        } else {
            refreshSelectionBoundsFromObjects();
        }
    }

    updateLayerDisplay();
    update();
    refreshMinimap();
    const QVector<ObjetPlace> erasedObjects = snapshotObjectsByIds(beforeObjects, erasedIds);
    sendObjectDelete(objectLayer->getId(), erasedIds, buildRestoreCommandsForObjects(objectLayer->getId(), erasedObjects));
}

bool MainWindow::startObjectBrushStroke(const QPoint& screenPos)
{
    if (m_interactionMode != InteractionMode::Brush || !isInMapViewport(screenPos)) {
        return false;
    }

    const int spriteIndex = chooseRandomSelectedSpriteIndex();
    if (spriteIndex < 0) {
        return false;
    }

    const QPoint worldPos = screenToClampedWorldInMap(screenPos);

    beginUndoTransaction();
    m_timerReseau->stop();
    m_pointsTraitCourant.clear();
    m_hasSentChunkDuringCurrentStroke = false;

    if (!placeSpriteOnMap(spriteIndex, worldPos)) {
        endUndoTransaction();
        return false;
    }

    m_isObjectBrushStroke = true;
    m_lastObjectBrushCursorWorld = QPointF(worldPos);
    m_distanceSinceLastObjectPlacement = 0.0;
    m_nextObjectPlacementSpacing = computeSpritePlacementSpacing(spriteIndex);
    return true;
}

void MainWindow::updateObjectBrushStroke(const QPoint& screenPos)
{
    if (!m_isObjectBrushStroke || !isInMapViewport(screenPos)) {
        return;
    }

    const QPointF targetWorld(screenToClampedWorldInMap(screenPos));
    QPointF segmentStart = m_lastObjectBrushCursorWorld;

    while (true) {
        const QVector2D segmentVector(targetWorld - segmentStart);
        const qreal segmentLength = segmentVector.length();
        if (segmentLength <= 0.0) {
            break;
        }

        if (m_distanceSinceLastObjectPlacement + segmentLength < m_nextObjectPlacementSpacing) {
            m_distanceSinceLastObjectPlacement += segmentLength;
            break;
        }

        const qreal neededDistance = m_nextObjectPlacementSpacing - m_distanceSinceLastObjectPlacement;
        const qreal ratio = neededDistance / segmentLength;
        const QPointF placementPoint(
            segmentStart.x() + (targetWorld.x() - segmentStart.x()) * ratio,
            segmentStart.y() + (targetWorld.y() - segmentStart.y()) * ratio
        );

        const int spriteIndex = chooseRandomSelectedSpriteIndex();
        if (spriteIndex < 0) {
            break;
        }

        if (!placeSpriteOnMap(spriteIndex, clampWorldToMap(QPoint(qRound(placementPoint.x()), qRound(placementPoint.y()))))) {
            break;
        }

        segmentStart = placementPoint;
        m_distanceSinceLastObjectPlacement = 0.0;
        m_nextObjectPlacementSpacing = computeSpritePlacementSpacing(spriteIndex);
    }

    m_lastObjectBrushCursorWorld = targetWorld;
}

void MainWindow::finishObjectBrushStroke()
{
    m_isObjectBrushStroke = false;
    m_distanceSinceLastObjectPlacement = 0.0;
    m_nextObjectPlacementSpacing = 1.0;
    endUndoTransaction();
}

bool MainWindow::startObjectEraserStroke(const QPoint& screenPos)
{
    if (m_interactionMode != InteractionMode::Eraser || !isInMapViewport(screenPos)) {
        return false;
    }

    auto* objectLayer = dynamic_cast<ObjectLayer*>(layer_manager.getActiveLayer());
    if (!objectLayer) {
        return false;
    }

    const QPoint worldPos = screenToClampedWorldInMap(screenPos);

    beginUndoTransaction();
    m_timerReseau->stop();
    m_pointsTraitCourant.clear();
    m_hasSentChunkDuringCurrentStroke = false;

    eraseObjectsOnObjectLayer(objectLayer, worldPos, worldPos);
    m_isObjectEraserStroke = true;
    m_lastObjectEraserWorld = worldPos;
    return true;
}

void MainWindow::updateObjectEraserStroke(const QPoint& screenPos)
{
    if (!m_isObjectEraserStroke || !isInMapViewport(screenPos)) {
        return;
    }

    auto* objectLayer = dynamic_cast<ObjectLayer*>(layer_manager.getActiveLayer());
    if (!objectLayer) {
        return;
    }

    const QPoint worldPos = screenToClampedWorldInMap(screenPos);
    if (worldPos == m_lastObjectEraserWorld) {
        return;
    }

    eraseObjectsOnObjectLayer(objectLayer, m_lastObjectEraserWorld, worldPos);
    m_lastObjectEraserWorld = worldPos;
}

void MainWindow::finishObjectEraserStroke()
{
    m_isObjectEraserStroke = false;
    endUndoTransaction();
}

// ============================================================================
// Événements souris et rendu de la zone de travail
// ============================================================================

bool MainWindow::tryPlaceSelectedSpriteAt(const QPoint& screenPos)
{
    if (m_interactionMode != InteractionMode::Brush) {
        return false;
    }

    return startObjectBrushStroke(screenPos);
}

QRect MainWindow::calculateBoundingRect(const QVector<QPoint>& points) {
    if (points.isEmpty()) return QRect();

    int minX = points[0].x(), maxX = points[0].x();
    int minY = points[0].y(), maxY = points[0].y();

    for (const QPoint& p : points) {
        if (p.x() < minX) minX = p.x();
        if (p.x() > maxX) maxX = p.x();
        if (p.y() < minY) minY = p.y();
        if (p.y() > maxY) maxY = p.y();
    }

    int padding = 2;
    return QRect(minX - padding, minY - padding,
                 maxX - minX + 2*padding, maxY - minY + 2*padding);
}

void MainWindow::mousePressEvent(QMouseEvent *event) {
    // L'ordre des tests donne la priorité aux modes spécialisés
    // (décalage, sélection d'objets, gomme objet, formes...) avant le trait pixel classique.
    if (event->button() != Qt::LeftButton) {
        return;
    }

    if (m_interactionMode == InteractionMode::LayerOffset) {
        if (isInMapViewport(event->pos()) && layer_manager.getActiveLayer()) {
            beginUndoTransaction();
            m_isDraggingLayer = true;
            m_layerDragLastScreen = event->pos();
            m_layerDragInitialOffset = layer_manager.getActiveLayer()->getOffset();
            refreshCursorForPosition(event->pos());
        }
        return;
    }

    if (m_interactionMode == InteractionMode::ObjectSelection) {
        Layer* activeLayer = layer_manager.getActiveLayer();
        if (!isLayerEditableByMe(activeLayer)) { // bloquer l'action en cas de verrouillage du layer
            showLayerLockedWarning(activeLayer->lockedByUsername());
            return; 
        }

        if (event->modifiers() & Qt::ControlModifier) {
            toggleObjectSelectionAt(event->pos());
            refreshCursorForPosition(event->pos());
            return;
        }

        if (startSelectedObjectsMove(event->pos())) {
            return;
        }

        startObjectSelection(event->pos());
        return;
    }

    if (startObjectEraserStroke(event->pos())) {
        return;
    }

    if (tryPlaceSelectedSpriteAt(event->pos())) {
        return;
    }

    if (isShapeDrawingActive()) {
        auto* activePixelLayer = dynamic_cast<PixelLayer*>(layer_manager.getActiveLayer());
        if (!isInMapViewport(event->pos()) || !toolManager.getActiveTool() || !activePixelLayer) {
            return;
        }

        m_timerReseau->stop();
        m_pointsTraitCourant.clear();
        m_hasSentChunkDuringCurrentStroke = false;
        beginPixelStrokeUndo(activePixelLayer);
        m_isDraggingShape = true;
        m_shapeAnchorWorld = screenToClampedWorldInMap(event->pos());
        m_shapeCurrentWorld = m_shapeAnchorWorld;
        update();
        return;
    }

    outil* currentTool  = toolManager.getActiveTool();
    Layer* activeLayer = layer_manager.getActiveLayer();

    if (currentTool && activeLayer) {
        if (!isLayerEditableByMe(activeLayer)) { // bloquer l'action en cas de verrouillage du layer
            showLayerLockedWarning(activeLayer->lockedByUsername());
            return; 
        }

        if (event->pos().x() >= m_offsetX && event->pos().y() >= m_offsetY) {
            QPoint posSurViewport = event->pos() - QPoint(m_offsetX, m_offsetY);
            QPoint worldPos = screenToWorld(posSurViewport);

            if (worldPos.x() >= 0 && worldPos.x() < getMapWidth() &&
                worldPos.y() >= 0 && worldPos.y() < getMapHeight()) {

                m_pointsTraitCourant.clear();
                m_hasSentChunkDuringCurrentStroke = false;
                beginPixelStrokeUndo(dynamic_cast<PixelLayer*>(activeLayer));

                m_timerReseau->start();

                currentTool->setDernierePosition(worldPos);
                currentTool->appliquer(worldPos, *activeLayer);

                m_pointsTraitCourant.append(worldPos);

                int brushSize = static_cast<int>(currentTool->getTailleCurseur());
                update(strokeDirtyRect(worldPos, worldPos, brushSize));
                refreshMinimap();
            }
        }
    }
}

void MainWindow::mouseMoveEvent(QMouseEvent *event) {

    if (m_spriteSelector && m_spriteSelector->isVisible()) {
        QPoint globalPos = event->globalPosition().toPoint();

        if (m_spriteSelector->rect().contains(m_spriteSelector->mapFromGlobal(globalPos))) {
            setCursor(Qt::ArrowCursor);
            return;
        }
    }
    refreshCursorForPosition(event->pos());

    if (m_isDraggingLayer && (event->buttons() & Qt::LeftButton)) {
        const QPoint screenDelta = event->pos() - m_layerDragLastScreen;
        const QPoint worldDelta(qRound(screenDelta.x() / m_zoom),
                                qRound(screenDelta.y() / m_zoom));
        if (!worldDelta.isNull()) {
            Layer* active = layer_manager.getActiveLayer();
            if (active) {
                layer_manager.moveLayerOffset(active->getId(), worldDelta);
                update();
            }
            m_layerDragLastScreen = event->pos();
        }
        return;
    }

    if (m_isSelectingObjects) {
        updateObjectSelection(event->pos());
        return;
    }

    if (m_isMovingSelectedObjects) {
        updateSelectedObjectsMove(event->pos());
        return;
    }

    if (m_isDraggingShape && (event->buttons() & Qt::LeftButton)) {
        const QPoint newWorld = screenToClampedWorldInMap(event->pos());
        if (newWorld != m_shapeCurrentWorld) {
            m_shapeCurrentWorld = newWorld;
            update();
        }
        return;
    }

    if (m_isObjectBrushStroke && (event->buttons() & Qt::LeftButton)) {
        updateObjectBrushStroke(event->pos());
        return;
    }

    if (m_isObjectEraserStroke && (event->buttons() & Qt::LeftButton)) {
        updateObjectEraserStroke(event->pos());
        return;
    }

    if (m_interactionMode != InteractionMode::Brush && m_interactionMode != InteractionMode::Eraser) {
        return;
    }

    if (event->buttons() & Qt::LeftButton) {
        outil* currentTool  = toolManager.getActiveTool();
        Layer* activeLayer = layer_manager.getActiveLayer();

        if (currentTool && activeLayer) {
            if (!isLayerEditableByMe(activeLayer)) { return; }

            if (event->pos().x() >= m_offsetX && event->pos().y() >= m_offsetY) {
                QPoint posSurViewport = event->pos() - QPoint(m_offsetX, m_offsetY);
                QPoint worldPos = screenToWorld(posSurViewport);

                if (worldPos.x() >= 0 && worldPos.x() < getMapWidth() &&
                    worldPos.y() >= 0 && worldPos.y() < getMapHeight()) {

                    QPoint prevWorld = m_pointsTraitCourant.isEmpty()
                                       ? worldPos : m_pointsTraitCourant.last();
                    currentTool->appliquer(worldPos, *activeLayer);

                    if (m_pointsTraitCourant.isEmpty() ||
                        m_pointsTraitCourant.last() != worldPos) {
                        m_pointsTraitCourant.append(worldPos);
                    }

                    int brushSize = static_cast<int>(currentTool->getTailleCurseur());
                    update(strokeDirtyRect(prevWorld, worldPos, brushSize));
                    refreshMinimap();
                }
            }
        }
    }
}

void MainWindow::mouseReleaseEvent(QMouseEvent *event) {
    if (event->button() != Qt::LeftButton) {
        return;
    }

    if (m_interactionMode == InteractionMode::LayerOffset) {
        m_isDraggingLayer = false;
        // Envoyer l'offset final au serveur une seule fois, à la fin du drag
        Layer* active = layer_manager.getActiveLayer();
        if (active) {
            const QPoint off = active->getOffset();
            sendMsgLayerOffset(active->getId(), off.x(), off.y(), m_layerDragInitialOffset.x(), m_layerDragInitialOffset.y());
        }
        endUndoTransaction();
        refreshCursorForPosition(event->pos());
        return;
    }

    if (m_interactionMode == InteractionMode::ObjectSelection) {
        if (m_isMovingSelectedObjects) {
            finishSelectedObjectsMove();
        } else {
            finishObjectSelection();
        }
        refreshCursorForPosition(event->pos());
        return;
    }

    if (m_isObjectBrushStroke) {
        finishObjectBrushStroke();
        refreshCursorForPosition(event->pos());
        return;
    }

    if (m_isObjectEraserStroke) {
        finishObjectEraserStroke();
        refreshCursorForPosition(event->pos());
        return;
    }

    if (m_isDraggingShape) {
        m_shapeCurrentWorld = screenToClampedWorldInMap(event->pos());

        auto* activePixelLayer = dynamic_cast<PixelLayer*>(layer_manager.getActiveLayer());
        outil* currentTool = toolManager.getActiveTool();
        const QVector<QPoint> shapePoints = buildShapeStrokePoints(currentShapeRectWorld());

        if (activePixelLayer && currentTool && !shapePoints.isEmpty()) {
            currentTool->setDernierePosition(shapePoints.first());
            for (const QPoint& point : shapePoints) {
                currentTool->appliquer(point, *activePixelLayer);
            }
            sendPoints(shapePoints);
        }

        m_isDraggingShape = false;
        endUndoTransaction();
        update();
        refreshCursorForPosition(event->pos());
        return;
    }

    m_timerReseau->stop();

    bool shouldSendFinal =
        (!m_pointsTraitCourant.isEmpty() && !m_hasSentChunkDuringCurrentStroke) ||
        (m_pointsTraitCourant.size() >= 2);

    if (shouldSendFinal) {
        sendPoints(m_pointsTraitCourant);
    }

    m_pointsTraitCourant.clear();
    m_hasSentChunkDuringCurrentStroke = false;
    endUndoTransaction();

    refreshCursorForPosition(event->pos());
}

void MainWindow::paintEvent(QPaintEvent *event) {
    QPainter painter(this);

    // Ordre de rendu : fond général, viewport, damier, couches visibles,
    // overlays de sélection/forme, puis contour de la carte.
    painter.fillRect(rect(), QColor("#2b2d31"));

    const QRect viewport(m_offsetX, m_offsetY, width() - m_offsetX, height() - m_offsetY);

    // ── Fix :f lip AVANT le fillRect du fond canvas ──────────────────────
    painter.setClipRect(viewport);
    // ────────────────────────────────────────────────────────────────────────

    const QRect exposed = event->rect().intersected(viewport);
    if (exposed.isEmpty()) return;
    painter.fillRect(viewport, QColor("#1c1e21"));

    painter.save();
    painter.translate(m_offsetX, m_offsetY);
    painter.scale(m_zoom, m_zoom);
    painter.translate(-m_camera);

    QRectF exposedWorld(
        m_camera.x() + (exposed.x() - m_offsetX) / m_zoom,
        m_camera.y() + (exposed.y() - m_offsetY) / m_zoom,
        exposed.width() / m_zoom,
        exposed.height() / m_zoom
    );

    QRectF documentRect(0, 0, getMapWidth(), getMapHeight());
    QRectF clippedWorld = exposedWorld.intersected(documentRect);
    if (clippedWorld.isEmpty()) {
        painter.restore();
        return;
    }

    static QPixmap checker(32, 32);
    static bool checkerInit = false;
    if (!checkerInit) {
        checker.fill(Qt::white);
        QPainter pC(&checker);
        pC.fillRect(0, 0, 16, 16, QColor(210, 210, 210));
        pC.fillRect(16, 16, 16, 16, QColor(210, 210, 210));
        pC.end();
        checkerInit = true;
    }
    painter.fillRect(clippedWorld, QBrush(checker));

    for (Layer* layer : layer_manager.getLayers()) {
        if (!layer || !layer->isVisible()) continue;
        const QPoint off = layer->getOffset();
        const QRectF src = clippedWorld.translated(-off.x(), -off.y());
        painter.drawImage(clippedWorld, layer->getImage(), src);
    }

    if (m_objectSelectionRectWorld.isValid() && !m_objectSelectionRectWorld.isNull()) {
        const QRect selectionRect = m_objectSelectionRectWorld.normalized();
        QPen selectionPen(QColor(26, 83, 178, 220), 2.0 / m_zoom);
        painter.setPen(selectionPen);
        painter.setBrush(QColor(80, 160, 255, 70));
        painter.drawRect(selectionRect);
    }

    drawShapePreview(painter);

    painter.setPen(QPen(Qt::red, 2.0 / m_zoom));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(documentRect);

    painter.restore();
}

// ============================================================================
// Choix des outils et mise à jour de l'interface associée
// ============================================================================

void MainWindow::choix_brosse() {
    m_selectedSpritePlacementIndex = -1;
    m_isObjectBrushStroke = false;
    m_isObjectEraserStroke = false;
    m_isDraggingShape = false;
    m_shapeDrawMode = ShapeDrawMode::None;
    updateShapesButtonLabel();
    sprites.clear_selection();
    if (m_spriteSelector) {
        m_spriteSelector->setSelectedSprites({});
    }
    ensureActivePixelLayer();
    updateLayerDisplay();

    toolManager.setActiveTool(toolManager.getTools()[0]);
    setInteractionMode(InteractionMode::Brush);
    int tailleActuelle = static_cast<int>(toolManager.getActiveTool()->getTailleCurseur());
    ui->sliderTaille->setValue(tailleActuelle);
    if (auto* brosse = dynamic_cast<outilbrosse*>(toolManager.getActiveTool())) {
        ui->sliderOpacite->setValue(qBound(0, qRound(brosse->getOpacity() * 100.0f), 100));
    }
    update_curseur();
}

void MainWindow::choix_gomme() {
    m_selectedSpritePlacementIndex = -1;
    m_isObjectBrushStroke = false;
    m_isObjectEraserStroke = false;
    m_isDraggingShape = false;
    m_shapeDrawMode = ShapeDrawMode::None;
    updateShapesButtonLabel();
    sprites.clear_selection();
    if (m_spriteSelector) {
        m_spriteSelector->setSelectedSprites({});
    }
    updateLayerDisplay();

    toolManager.setActiveTool(toolManager.getTools()[1]);
    setInteractionMode(InteractionMode::Eraser);
    int tailleActuelle = static_cast<int>(toolManager.getActiveTool()->getTailleCurseur());
    ui->sliderTaille->setValue(tailleActuelle);
    update_curseur();
}

void MainWindow::choix_selection_objets()
{
    m_selectedSpritePlacementIndex = -1;
    m_isObjectBrushStroke = false;
    m_isObjectEraserStroke = false;
    m_isDraggingShape = false;
    m_shapeDrawMode = ShapeDrawMode::None;
    updateShapesButtonLabel();
    sprites.clear_selection();
    if (m_spriteSelector) {
        m_spriteSelector->setSelectedSprites({});
    }
    if (auto* objectLayer = currentEditableObjectLayer(true)) {
        layer_manager.setActiveLayer(objectLayer->getId());
        updateLayerDisplay();
    }
    setInteractionMode(InteractionMode::ObjectSelection);
    refreshCursorForPosition(mapFromGlobal(QCursor::pos()));
}

void MainWindow::choix_decalage_objets()
{
    choix_selection_objets();
}

void MainWindow::changer_couleur() {
    outil* currentTool = toolManager.getActiveTool();
    if (outilbrosse* brosse = dynamic_cast<outilbrosse*>(currentTool)) {
        QColor couleurActuelle = brosse->getCouleur();
        QColor nouvelle = QColorDialog::getColor(couleurActuelle, this);
        if (nouvelle.isValid()) {
            nouvelle.setAlphaF(couleurActuelle.alphaF());
            brosse->setCouleur(nouvelle);
        }
    }
}

void MainWindow::changer_taille(int valeur) {
    outil* currentTool = toolManager.getActiveTool();
    if (currentTool) {
        const double meters = toolSizeMetersFromPixels(valeur);
        currentTool->setTailleCurseur(static_cast<float>(toolSizePixelsFromMeters(meters)));
    }
}

void MainWindow::changer_opacite(int valeur) {
    outil* currentTool = toolManager.getActiveTool();
    if (outilbrosse* brosse = dynamic_cast<outilbrosse*>(currentTool)) {
        brosse->setOpacity(static_cast<float>(qBound(0, valeur, 100)) / 100.0f);
    }
}

// ===== LAYERS UI =====
// ============================================================================
// Panneau des couches et interactions associées
// ============================================================================
void MainWindow::updateLayerDisplay()
// La liste est reconstruite entièrement pour refléter l'état courant
// des couches (ordre, visibilité, couche active et verrouillage).
{
    ui->layerList->blockSignals(true);
    ui->layerList->clear();

    Layer* activeLayer      = layer_manager.getActiveLayer();
    const auto& layers      = layer_manager.getLayers();
    const int   totalLayers = layers.size();

    static const QString rowStyleNormal = QStringLiteral(
        "QWidget#layerRow { background-color:#3a3d42; border-bottom:1px solid #1e2022; }"
        "QWidget#layerRow:hover { background-color:#4a7fa5; }"
    );
    static const QString rowStyleActive = QStringLiteral(
        "QWidget#layerRow { background-color:#2e6b44; border-bottom:1px solid #1e2022; }"
    );
    static const QString rowStyleLocked = QStringLiteral(
        "QWidget#layerRow { background-color:#5a3a3a; border-bottom:1px solid #1e2022; }"
        "QWidget#layerRow:hover { background-color:#6a4a4a; }"
    );
    static const QString rowStyleLockedByMe = QStringLiteral(
        "QWidget#layerRow { background-color:#3a4a2e; border-bottom:1px solid #1e2022; }"
        "QWidget#layerRow:hover { background-color:#4a5a3a; }"
    );
    static const QString checkStyle = QStringLiteral(
        "QCheckBox { spacing:0px; background:transparent; }"
        "QCheckBox::indicator { width:13px; height:13px; border-radius:3px;"
        "  border:1px solid #666; background:#2b2d31; }"
        "QCheckBox::indicator:checked { background:#4aa3e8; border:1px solid #4aa3e8; }"
        "QCheckBox::indicator:hover   { border:1px solid #88bbdd; }"
    );
    static const QString arrowContainerStyle = QStringLiteral(
        "QWidget#arrowContainer { background-color:#1a1c1e;"
        "  border:1px solid #111315; border-radius:3px; }"
    );
    static const QString btnUpStyle = QStringLiteral(
        "QPushButton { background-color:#3d6a96; color:#dce8f5; border:none;"
        "  border-bottom:1px solid #111315; border-radius:0px;"
        "  font-size:9px; font-weight:bold; padding:0px; }"
        "QPushButton:hover   { background-color:#5288b8; }"
        "QPushButton:pressed { background-color:#2a4f72; }"
        "QPushButton:disabled{ background-color:#252830; color:#485060; }"
    );
    static const QString btnDownStyle = QStringLiteral(
        "QPushButton { background-color:#3d6a96; color:#dce8f5; border:none;"
        "  border-radius:0px; font-size:9px; font-weight:bold; padding:0px; }"
        "QPushButton:hover   { background-color:#5288b8; }"
        "QPushButton:pressed { background-color:#2a4f72; }"
        "QPushButton:disabled{ background-color:#252830; color:#485060; }"
    );
    static const QString nameLabelStyle = QStringLiteral(
        "QLabel { color:#cdd1d8; font-size:12px; background:transparent; border:none; }"
    );
    static const QString nameLabelActiveStyle = QStringLiteral(
        "QLabel { color:#ffffff; font-size:12px; font-weight:bold;"
        "  background:transparent; border:none; }"
    );
    static const QString nameLabelLockedStyle = QStringLiteral(
        "QLabel { color:#ffaaaa; font-size:12px; background:transparent; border:none; }"
    );
    // Style du bouton verrou quand déverrouillé (discret)
    static const QString btnLockUnlockedStyle = QStringLiteral(
        "QPushButton { background:transparent; border:none; color:#888; font-size:13px; padding:0px; }"
        "QPushButton:hover { color:#cccccc; }"
    );
    // Style du bouton verrou quand verrouillé par moi
    static const QString btnLockLockedByMeStyle = QStringLiteral(
        "QPushButton { background:transparent; border:none; color:#88cc44; font-size:13px; padding:0px; }"
        "QPushButton:hover { color:#aaee66; }"
    );
    // Style du bouton verrou quand verrouillé par quelqu'un d'autre (non cliquable)
    static const QString btnLockLockedByOtherStyle = QStringLiteral(
        "QPushButton { background:transparent; border:none; color:#ff6666; font-size:13px; padding:0px; }"
    );

    for (int i = totalLayers - 1; i >= 0; --i) {
        Layer* layer = layers[i];
        if (!layer) continue;

        const bool isActive      = (layer == activeLayer);
        const bool isLocked      = layer->isLocked();
        const bool isLockedByMe  = isLocked && (layer->lockedByUserId() == m_myUserId);
        const bool isLockedByOther = isLocked && !isLockedByMe;
        const int  layerId       = layer->getId();

        QListWidgetItem* item = new QListWidgetItem();
        item->setData(Qt::UserRole, layerId);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(layer->isVisible() ? Qt::Checked : Qt::Unchecked);
        ui->layerList->addItem(item);

        QWidget* row = new QWidget();
        row->setObjectName("layerRow");
        row->setAttribute(Qt::WA_StyledBackground, true);
        
        // Couleur de fond selon l'état
        if (isLockedByOther)
            row->setStyleSheet(rowStyleLocked);
        else if (isLockedByMe)
            row->setStyleSheet(rowStyleLockedByMe);
        else if (isActive)
            row->setStyleSheet(rowStyleActive);
        else
            row->setStyleSheet(rowStyleNormal);

        QHBoxLayout* hbox = new QHBoxLayout(row);
        hbox->setContentsMargins(6, 3, 4, 3);
        hbox->setSpacing(6);

        // ========== CHECKBOX VISIBILITÉ ==========
        QCheckBox* chkVisible = new QCheckBox(row);
        chkVisible->setChecked(layer->isVisible());
        chkVisible->setStyleSheet(checkStyle);
        chkVisible->setCursor(Qt::ArrowCursor);
        chkVisible->setToolTip("Visibilité");
        chkVisible->setFixedSize(15, 15);

        // ========== LABEL NOM (CLICKABLE) =========
        ClickableLayerLabel* nameLabel = new ClickableLayerLabel(layer->getName(), row);
        if (isLockedByOther) {
            nameLabel->setStyleSheet(nameLabelLockedStyle);
            nameLabel->setToolTip(QStringLiteral("Verrouillée par %1").arg(layer->lockedByUsername()));
        } else if (isActive) {
            nameLabel->setStyleSheet(nameLabelActiveStyle);
        } else {
            nameLabel->setStyleSheet(nameLabelStyle);
        }
        nameLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        nameLabel->setAlignment(Qt::AlignVCenter | Qt::AlignLeft);

        // ========== BOUTON VERROU ==========
        QPushButton* btnLock = new QPushButton(row);
        btnLock->setFixedSize(20, 20);
        btnLock->setCursor(Qt::ArrowCursor);

        if (!isLocked) {
            btnLock->setText(QStringLiteral("🔓"));
            btnLock->setStyleSheet(btnLockUnlockedStyle);
            btnLock->setToolTip(QStringLiteral("Verrouiller cette couche"));
            btnLock->setEnabled(true);
        } else if (isLockedByMe) {
            btnLock->setText(QStringLiteral("🔒"));
            btnLock->setStyleSheet(btnLockLockedByMeStyle);
            btnLock->setToolTip(QStringLiteral("Déverrouiller (verrouillée par vous)"));
            btnLock->setEnabled(true);
        } else {
            btnLock->setText(QStringLiteral("🔒"));
            btnLock->setStyleSheet(btnLockLockedByOtherStyle);
            btnLock->setToolTip(QStringLiteral("Verrouillée par %1").arg(layer->lockedByUsername()));
            btnLock->setEnabled(false);
        }

        // ========== FLÈCHES DE PRIORITÉ ==========
        QWidget* arrowContainer = new QWidget(row);
        arrowContainer->setObjectName("arrowContainer");
        arrowContainer->setAttribute(Qt::WA_StyledBackground, true);
        arrowContainer->setStyleSheet(arrowContainerStyle);
        arrowContainer->setFixedSize(28, 30);

        QVBoxLayout* vbox = new QVBoxLayout(arrowContainer);
        vbox->setContentsMargins(1, 1, 1, 1);
        vbox->setSpacing(0);

        QPushButton* btnUp   = new QPushButton("▲", arrowContainer);
        QPushButton* btnDown = new QPushButton("▼", arrowContainer);
        btnUp->setFixedSize(26, 14);
        btnDown->setFixedSize(26, 14);
        btnUp->setStyleSheet(btnUpStyle);
        btnDown->setStyleSheet(btnDownStyle);
        btnUp->setCursor(Qt::ArrowCursor);
        btnDown->setCursor(Qt::ArrowCursor);
        btnUp->setEnabled(i < totalLayers - 1);
        btnDown->setEnabled(i > 0);
        vbox->addWidget(btnUp);
        vbox->addWidget(btnDown);

        // ========== AJOUT AU LAYOUT ==========
        hbox->addWidget(chkVisible);
        hbox->addWidget(nameLabel);
        hbox->addWidget(btnLock);
        hbox->addWidget(arrowContainer);

        item->setSizeHint(QSize(0, 34));
        ui->layerList->setItemWidget(item, row);

        if (isActive) ui->layerList->setCurrentItem(item);

        // ========== CONNEXIONS ==========
        
        // Checkbox visibilité
        connect(chkVisible, &QCheckBox::toggled, this, [this, layerId](bool checked) {
            Layer* l = layer_manager.getLayer(layerId);
            if (l && l->isVisible() != checked) {
                const bool oldVisible = l->isVisible();
                layer_manager.toggleLayerVisibility(layerId);
                sendLayerVisibility(layerId, checked, oldVisible ? 1 : 0);
                updateLayerDisplay();
                update();
            }
        });

        connect(nameLabel, &ClickableLayerLabel::doubleClicked, this, [this, layerId]() {
        Layer* l = layer_manager.getLayer(layerId);
        if (!l) return;

        QString currentName = l->getName();
        bool ok = false;
        QString newName = QInputDialog::getText(
            this,
            QStringLiteral("Renommer le calque"),
            QStringLiteral("Nouveau nom :"),
            QLineEdit::Normal,
            currentName,
            &ok
        );

        if (ok && !newName.trimmed().isEmpty() && newName.trimmed() != currentName) {
            newName = newName.trimmed();
            l->setName(newName);
            sendMsgLayerRename(layerId, newName);
            updateLayerDisplay();
            update();
        }
        });

        // Bouton verrou
        connect(btnLock, &QPushButton::clicked, this, [this, layerId]() {
            Layer* l = layer_manager.getLayer(layerId);
            if (!l) return;

            if (!l->isLocked()) {
                sendMsgLayerLock(layerId);
            } else if (l->lockedByUserId() == m_myUserId) {
                sendMsgLayerUnlock(layerId);
            }
        });

        // Flèches priorité
        connect(btnUp, &QPushButton::clicked, this, [this, layerId]() {
            const int oldIndex = layer_manager.getIdxLayer(layerId);
            layer_manager.priorityLayerUp(layerId);
            sendMsgLayerPriority(layerId, layer_manager.getIdxLayer(layerId), oldIndex);
            updateLayerDisplay();
            update();
        });

        connect(btnDown, &QPushButton::clicked, this, [this, layerId]() {
            const int oldIndex = layer_manager.getIdxLayer(layerId);
            layer_manager.priorityLayerDown(layerId);
            sendMsgLayerPriority(layerId, layer_manager.getIdxLayer(layerId), oldIndex);
            updateLayerDisplay();
            update();
        });
    }

    ui->layerList->blockSignals(false);
}
// ================================================================
// LAYERS — CREATION
// ================================================================
void MainWindow::onAddLayer()
{

    Layer* newLayer = layer_manager.createPixelLayer("", getMapWidth(), getMapHeight());
    int layerId = newLayer->getId();
    LayerType layerType = newLayer->getType();


    sendMsgLayerCreationSuppr("create", layerId, newLayer->getName(), layerType);

    updateLayerDisplay();
    update();
}

void MainWindow::onRemoveLayer()
{
    int row = ui->layerList->currentRow();
    if (row >= 0) {
        QListWidgetItem* item = ui->layerList->item(row);
        int layerId = item->data(Qt::UserRole).toInt();

        const QJsonObject deletedLayerSnapshot = serializeLayerSnapshot(layer_manager.getLayer(layerId));
        if (layerId == m_selectedObjectLayerId) {
            clearObjectSelection();
        }

        layer_manager.removeLayer(layerId);
        sendMsgLayerCreationSuppr("delete", layerId, "", LayerType::unknown, deletedLayerSnapshot);

        updateLayerDisplay();
        update();
    }
}

void MainWindow::onLayerClicked(QListWidgetItem* item)
{
    if (!item) {
        qDebug() << "ERROR: item is null in onLayerClicked";
        return;
    }
    int layerId = item->data(Qt::UserRole).toInt();
    layer_manager.setActiveLayer(layerId);
    updateLayerDisplay();
    update();
}

// void MainWindow::onLayerDoubleClicked(QListWidgetItem* item)
// {
//     if (!item) {
//         qDebug() << "ERROR: item is null in onLayerDoubleClicked";
//         return;
//     }

//     int layerId = item->data(Qt::UserRole).toInt();
//     Layer* layer = layer_manager.getLayer(layerId);

//     if (!layer) {
//         qDebug() << "ERROR: layer is null in onLayerDoubleClicked";
//         return;
//     }
//     QString currentName = layer->getName();
 
//     bool ok = false;
//     QString newName = QInputDialog::getText(
//         this,
//         QStringLiteral("Renommer le calque"),
//         QStringLiteral("Nouveau nom :"),
//         QLineEdit::Normal,
//         currentName,
//         &ok
//     );
 
//     if (!ok || newName.trimmed().isEmpty() || newName.trimmed() == currentName) return;
 
//     newName = newName.trimmed();
//     layer->setName(newName);
//     sendMsgLayerRename(layerId, newName);
//     updateLayerDisplay();
//     update();
// }

 
void MainWindow::onLayerVisibilityChanged(QListWidgetItem* item)
{
    if (!item) return;
    int layerId = item->data(Qt::UserRole).toInt();
    Layer* layer = layer_manager.getLayer(layerId);
    const bool oldVisible = layer ? layer->isVisible() : true;
    layer_manager.toggleLayerVisibility(layerId);
    sendLayerVisibility(layerId, layer_manager.getLayer(layerId) ? layer_manager.getLayer(layerId)->isVisible() : true, oldVisible ? 1 : 0);
    updateLayerDisplay();
    update();
}
// ================================================================
// LAYERS - Offset de rendu (drag souris)
// ================================================================

void MainWindow::choix_layer_offset()
{
    m_selectedSpritePlacementIndex = -1;
    m_isObjectBrushStroke = false;
    m_isObjectEraserStroke = false;
    m_isDraggingShape = false;
    m_shapeDrawMode = ShapeDrawMode::None;
    updateShapesButtonLabel();
    sprites.clear_selection();
    if (m_spriteSelector) {
        m_spriteSelector->setSelectedSprites({});
    }
    m_isDraggingLayer = false;
    setInteractionMode(InteractionMode::LayerOffset);
    refreshCursorForPosition(mapFromGlobal(QCursor::pos()));
}

void MainWindow::onLayerOffsetReset()
{
    Layer* active = layer_manager.getActiveLayer();
    if (!active) return;
    const QPoint oldOffset = active->getOffset();
    beginUndoTransaction();
    layer_manager.resetLayerOffset(active->getId());
    sendMsgLayerOffset(active->getId(), 0, 0, oldOffset.x(), oldOffset.y());
    endUndoTransaction();
    update();
}

// ===== RESEAU — ENVOI =====
// ============================================================================
// Synchronisation réseau des traits pixel
// ============================================================================

void MainWindow::sendPoints(const QVector<QPoint>& points) {
    if (!m_ws || !m_ws->isValid()) return;

    outil*  outil_actuel  = toolManager.getActiveTool();
    Layer* activeLayer = layer_manager.getActiveLayer();
    if (!outil_actuel || !activeLayer) return;

    QJsonArray pointsArray;
    for (const QPoint& p : points) {
        QJsonObject pointObj;
        pointObj["x"] = p.x();
        pointObj["y"] = p.y();
        pointsArray.append(pointObj);
    }

    QJsonObject colorObj;
    QJsonObject brushObj;
    brushObj["size"] = outil_actuel->getTailleCurseur();
    QString shapeStr = QStringLiteral("round");

    if (outilbrosse* b = dynamic_cast<outilbrosse*>(outil_actuel)) {
        brushObj["type"] = "brush";
        QColor c = b->getCouleur();
        colorObj["r"] = c.red();
        colorObj["g"] = c.green();
        colorObj["b"] = c.blue();
        colorObj["a"] = c.alphaF();
        shapeStr = brushShapeToPayload(b->getShape());
    } else if (outilgomme* e = dynamic_cast<outilgomme*>(outil_actuel)) {
        brushObj["type"] = "eraser";
        colorObj["r"] = 0; colorObj["g"] = 0; colorObj["b"] = 0; colorObj["a"] = 1.0;
        shapeStr = brushShapeToPayload(e->getShape());
    } else {
        return;
    }

    brushObj["shape"] = shapeStr;

    QJsonObject strokePayload;
    strokePayload["layerId"] = QString::number(activeLayer->getId());
    strokePayload["points"]  = pointsArray;
    strokePayload["color"]   = colorObj;
    strokePayload["brush"]   = brushObj;

    QJsonArray undoCommands;
    if (m_pendingPixelUndoLayerId == activeLayer->getId() && !m_pendingPixelUndoBeforeImage.isNull()) {
        QJsonObject undoPayload;
        undoPayload["layerId"] = QString::number(activeLayer->getId());
        undoPayload["imagePngBase64"] = encodeImageToBase64Png(m_pendingPixelUndoBeforeImage);
        undoCommands.append(makeUndoCommand(QStringLiteral("layer.bitmap.replace"), undoPayload));
    }
    attachUndoMetadata(strokePayload, undoCommands);

    QJsonObject fullMessage;
    fullMessage["type"]    = "req.pixel.brush.stroke";
    fullMessage["payload"] = strokePayload;

    m_ws->sendTextMessage(QString::fromUtf8(QJsonDocument(fullMessage).toJson(QJsonDocument::Compact)));
}

// ===== RESEAU — RECEPTION =====

void MainWindow::receivePoints(const QVariantMap &rawPayload) {
    if (rawPayload.isEmpty()) return;

    QVariantMap strokeData = rawPayload;
    if (strokeData.contains("stroke") && strokeData["stroke"].canConvert<QVariantMap>()) {
        strokeData = strokeData["stroke"].toMap();
    }

    if (strokeData.isEmpty()) return;

    int targetLayerId = strokeData["layerId"].toString().toInt();
    Layer* targetLayer = layer_manager.getLayer(targetLayerId);
    if (!targetLayer) return;

    QVariantMap colorMap = strokeData["color"].toMap();
    QColor brushColor(
        colorMap["r"].toInt(),
        colorMap["g"].toInt(),
        colorMap["b"].toInt()
    );
    double alpha = qBound(0.0, colorMap.value("a", 1.0).toDouble(), 1.0);
    brushColor.setAlphaF(alpha);

    QVariantMap brushMap  = strokeData["brush"].toMap();
    QString brushType     = brushMap["type"].toString();
    int brushSize         = qMax(1, static_cast<int>(brushMap.value("size", 1.0).toDouble()));
    QString shapeStr      = brushMap.value("shape", QString("round")).toString();
    const StrokeShape strokeShape = brushShapeFromPayload(shapeStr);

    const QVariantList pointsList = strokeData["points"].toList();
    if (pointsList.isEmpty()) return;

    QPen pen(brushColor);
    pen.setWidth(brushSize);
    pen.setJoinStyle(Qt::RoundJoin);
    if (strokeShape == StrokeShape::Square) {
        pen.setCapStyle(Qt::SquareCap);
    } else {
        pen.setCapStyle(Qt::RoundCap);
    }

    bool hasPrev = false;
    QPoint prev;

    for (const QVariant& ptVar : pointsList) {
        QVariantMap ptMap = ptVar.toMap();
        QPoint p(ptMap["x"].toInt(), ptMap["y"].toInt());
        QPoint p0 = hasPrev ? prev : p;

        if (brushType == "eraser") {
            targetLayer->supprimer(p0, p, static_cast<float>(brushSize), strokeShape);
        } else {
            targetLayer->dessiner(p0, p, pen, strokeShape);
        }

        prev = p;
        hasPrev = true;
    }

    markVisualStateDirty(false);
}

// ============================================================================
// Réception et dispatch des messages réseau
// ============================================================================

void MainWindow::markVisualStateDirty(bool layerPanelChanged)
{
    if (m_isReplayingHistory) {
        m_pendingCanvasRefresh = true;
        if (layerPanelChanged) {
            m_pendingLayerPanelRefresh = true;
        }
        return;
    }

    if (layerPanelChanged) {
        updateLayerDisplay();
    }

    update();
    refreshMinimap();
}

void MainWindow::applyIncomingEvent(const QVariantMap& data)
{
    QString type = data.value("type").toString();
    QVariantMap payload = data.value("payload").toMap();

    // ---- Strokes en temps réel (depuis un autre client) ----
    if (type == "evt.pixel.stroke.applied") {
        receivePoints(payload);
    }
    // ---- Historique au join : strokes sauvegardés en DB ----
    else if (type == "pixel.brush.stroke") {
        receivePoints(payload);
    }
    else if (type == "object.sprite.place" || type == "evt.object.sprite.placed") {
        QVariantMap enrichedPayload = payload;
        const qulonglong serverSeq = data.value("serverSeq").toULongLong();
        if (enrichedPayload.contains("sprite") && enrichedPayload["sprite"].canConvert<QVariantMap>()) {
            QVariantMap spriteMap = enrichedPayload["sprite"].toMap();
            if (!spriteMap.contains("serverSeq") && serverSeq > 0) {
                spriteMap["serverSeq"] = static_cast<qulonglong>(serverSeq);
            }
            enrichedPayload["sprite"] = spriteMap;
        } else if (!enrichedPayload.contains("serverSeq") && serverSeq > 0) {
            enrichedPayload["serverSeq"] = static_cast<qulonglong>(serverSeq);
        }
        receiveSpritePlacement(enrichedPayload);
    }
    else if (type == "object.selection.move" || type == "evt.object.selection.moved") {
        receiveObjectMove(payload);
    }
    else if (type == "object.selection.delete" || type == "evt.object.selection.deleted") {
        receiveObjectDelete(payload);
    }
    else if (type == "project.sprites.sync" || type == "evt.project.sprites.synced") {
        receiveProjectSpritesSync(payload);
    }
    // Les messages liés aux couches sont délégués à un handler dédié afin
    // de centraliser la logique create/delete/priority/offset/lock.
    else if (type.startsWith("layer.") || type.startsWith("evt.layer.")) {
        receivedMsgLayer(type, payload);
    }
}

void MainWindow::loadProjectHistory(const QJsonArray& history)
{
    if (history.isEmpty()) {
        return;
    }

    m_isReplayingHistory = true;
    m_pendingCanvasRefresh = false;
    m_pendingLayerPanelRefresh = false;

    setUpdatesEnabled(false);

    for (const QJsonValue& value : history) {
        if (!value.isObject()) {
            continue;
        }

        applyIncomingEvent(value.toObject().toVariantMap());
    }

    setUpdatesEnabled(true);

    m_isReplayingHistory = false;

    if (m_pendingLayerPanelRefresh) {
        updateLayerDisplay();
    }

    if (m_pendingCanvasRefresh) {
        update();
        refreshMinimap();
    }
}

void MainWindow::onTextMessageReceived(const QString &message) {
    QJsonDocument doc = QJsonDocument::fromJson(message.toUtf8());
    if (!doc.isObject()) return;

    applyIncomingEvent(doc.toVariant().toMap());
}

//====================================================
// MESSAGE ENTRANT : Layer
//====================================================
void MainWindow::receivedMsgLayer(const QString& type, const QVariantMap& payload)
{
    // ---- Création ----
    if (type == "layer.create" || type == "evt.layer.created") {
        int layerId         = payload["layerId"].toString().toInt();
        QString name        = payload.value("name", "Layer " + QString::number(layerId)).toString();
        LayerType layerType = stringToLayerType(payload["layerType"].toString());

        if (layer_manager.getLayer(layerId)) return;

        layer_manager.createLayerWithId(layerType, layerId, name);
        markVisualStateDirty(true);
    }
    // ---- Suppression ----
    else if (type == "layer.delete" || type == "evt.layer.deleted") {
        int layerId = payload["layerId"].toString().toInt();

        if (!layer_manager.getLayer(layerId)) return;

        if (layerId == m_selectedObjectLayerId) clearObjectSelection();
        layer_manager.removeLayer(layerId);
        markVisualStateDirty(true);
    }
    // ---- Priorité ----
    else if (type == "layer.priority" || type == "evt.layer.priority") {
        int layerId  = payload["layerId"].toString().toInt();
        int newIndex = payload["newIndex"].toInt();

        if (!layer_manager.getLayer(layerId) || newIndex < 0) return;

        layer_manager.moveLayerToIdx(layerId, newIndex);
        markVisualStateDirty(true);
    }
    // ---- Offset ----
    else if (type == "layer.offset" || type == "evt.layer.offset") {
        int layerId = payload["layerId"].toString().toInt();
        int dx      = payload.value("dx", 0).toInt();
        int dy      = payload.value("dy", 0).toInt();

        if (!layer_manager.getLayer(layerId)) return;

        layer_manager.setLayerOffset(layerId, QPoint(dx, dy));
        markVisualStateDirty(false);
    }
    else if (type == "layer.visibility" || type == "evt.layer.visibility") {
        receiveLayerVisibility(payload);
    }
    else if (type == "layer.bitmap.replace" || type == "evt.layer.bitmap.replaced") {
        receiveLayerBitmapReplace(payload);
    }
    // ---- Verrou ----
    else if (type == "layer.lock" || type == "evt.layer.locked") {
        int layerId       = payload["layerId"].toString().toInt();
        int lockerUserId  = payload["userId"].toInt();
        QString lockerUsername = payload["username"].toString();

        if (layer_manager.lockLayer(layerId, lockerUserId, lockerUsername)) {
            markVisualStateDirty(true);
            // Si c'est moi qui viens de verrouiller, confirmer dans la statusbar
            if (lockerUserId == m_myUserId && ui->statusbar) {
                ui->statusbar->showMessage(
                    QStringLiteral("🔒 Couche verrouillée par vous"), 2000);
            }
        }
    }
    // ---- Déverrou ----
    else if (type == "layer.unlock" || type == "evt.layer.unlocked") {
        int layerId      = payload["layerId"].toString().toInt();
        int unlockerUserId = payload["userId"].toInt();
        bool force       = payload.value("forceUnlock", false).toBool();

        layer_manager.unlockLayer(layerId, unlockerUserId, force);
        markVisualStateDirty(true);
    }
    // ---- Rename ----
    else if (type == "layer.rename" || type == "evt.layer.renamed") {
        int layerId = payload["layerId"].toString().toInt();
        QString newName = payload.value("name").toString();
        layer_manager.renameLayer(layerId, newName);

        markVisualStateDirty(true);
    }
}

// ============================================================================
// Envoi des actions - création ou suppression - liées aux couches vers le serveur
// ============================================================================

void MainWindow::sendMsgLayerCreationSuppr(const QString& action, int layerId, const QString& layerName, LayerType layerType, const QJsonObject& deletedLayerSnapshot)
{
    if (!m_ws || !m_ws->isValid()) {
        return;
    }

    if (action == "create") {
        QJsonObject layerPayload;
        layerPayload["layerId"]   = QString::number(layerId);
        layerPayload["name"]      = layerName;
        layerPayload["layerType"] = layerTypeToString(layerType);

        QJsonArray undoCommands;
        QJsonObject undoPayload;
        undoPayload["layerId"] = QString::number(layerId);
        undoCommands.append(makeUndoCommand(QStringLiteral("layer.delete"), undoPayload));
        attachUndoMetadata(layerPayload, undoCommands);

        QJsonObject fullMessage;
        fullMessage["type"]    = "req.layer.create";
        fullMessage["payload"] = layerPayload;

        QJsonDocument doc(fullMessage);
        m_ws->sendTextMessage(QString::fromUtf8(doc.toJson(QJsonDocument::Compact)));

        qDebug() << "Layer create message sent: layerId=" << layerId
                 << "layerType=" << layerTypeToString(layerType);

    } else if (action == "delete") {
        QJsonObject layerPayload;
        layerPayload["layerId"] = QString::number(layerId);
        attachUndoMetadata(layerPayload, buildRestoreCommandsForLayerSnapshot(deletedLayerSnapshot));

        QJsonObject fullMessage;
        fullMessage["type"]    = "req.layer.delete";
        fullMessage["payload"] = layerPayload;

        QJsonDocument doc(fullMessage);
        m_ws->sendTextMessage(QString::fromUtf8(doc.toJson(QJsonDocument::Compact)));

        qDebug() << "Layer delete message sent: layerId=" << layerId;
    }
}
//====================================================
// ENVOI AU SERVEUR : Changement de priorité d'un layer
//====================================================
void MainWindow::sendMsgLayerPriority(int layerId, int newIndex, int oldIndex)
{
    if (!m_ws || !m_ws->isValid()) return;

    QJsonObject layerPayload;
    layerPayload["layerId"]  = QString::number(layerId);
    layerPayload["newIndex"] = newIndex;

    QJsonArray undoCommands;
    if (oldIndex >= 0) {
        QJsonObject undoPayload;
        undoPayload["layerId"] = QString::number(layerId);
        undoPayload["newIndex"] = oldIndex;
        undoCommands.append(makeUndoCommand(QStringLiteral("layer.priority"), undoPayload));
    }
    attachUndoMetadata(layerPayload, undoCommands);

    QJsonObject fullMessage;
    fullMessage["type"]    = "req.layer.priority";
    fullMessage["payload"] = layerPayload;

    QJsonDocument doc(fullMessage);
    m_ws->sendTextMessage(QString::fromUtf8(doc.toJson(QJsonDocument::Compact)));

    qDebug() << "Layer move message sent: layerId=" << layerId << "newIndex=" << newIndex;
}

//====================================================
// ENVOI AU SERVEUR : décalage d'un layer
//====================================================
void MainWindow::sendMsgLayerOffset(int layerId, int offsetX, int offsetY, int oldOffsetX, int oldOffsetY)
{
    if (!m_ws || !m_ws->isValid()) return;

    QJsonObject layerPayload;
    layerPayload["layerId"] = QString::number(layerId);
    layerPayload["dx"]      = offsetX;
    layerPayload["dy"]      = offsetY;

    QJsonArray undoCommands;
    if (oldOffsetX != std::numeric_limits<int>::min() && oldOffsetY != std::numeric_limits<int>::min()) {
        QJsonObject undoPayload;
        undoPayload["layerId"] = QString::number(layerId);
        undoPayload["dx"] = oldOffsetX;
        undoPayload["dy"] = oldOffsetY;
        undoCommands.append(makeUndoCommand(QStringLiteral("layer.offset"), undoPayload));
    }
    attachUndoMetadata(layerPayload, undoCommands);

    QJsonObject fullMessage;
    fullMessage["type"]    = "req.layer.offset";
    fullMessage["payload"] = layerPayload;

    QJsonDocument doc(fullMessage);
    m_ws->sendTextMessage(QString::fromUtf8(doc.toJson(QJsonDocument::Compact)));

    qDebug() << "Layer offset message sent: layerId=" << layerId
             << "dx=" << offsetX << "dy=" << offsetY;
}

//====================================================
// ENVOI AU SERVEUR : verrouillage d'un layer
//====================================================
void MainWindow::sendMsgLayerLock(int layerId)
{
    if (!m_ws || !m_ws->isValid()) return;

    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);

    QJsonObject fullMessage;
    fullMessage["type"]    = "req.layer.lock";
    fullMessage["payload"] = payload;

    m_ws->sendTextMessage(QString::fromUtf8(QJsonDocument(fullMessage).toJson(QJsonDocument::Compact)));
}

void MainWindow::sendMsgLayerUnlock(int layerId)
{
    if (!m_ws || !m_ws->isValid()) return;

    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);

    QJsonObject fullMessage;
    fullMessage["type"]    = "req.layer.unlock";
    fullMessage["payload"] = payload;

    m_ws->sendTextMessage(QString::fromUtf8(QJsonDocument(fullMessage).toJson(QJsonDocument::Compact)));
}

//====================================================
// ENVOI AU SERVEUR : renommage d'un layer
//====================================================
void MainWindow::sendMsgLayerRename(int layerId, const QString& newName)
{
    if (!m_ws || !m_ws->isValid()) return;
 
    QJsonObject layerPayload;
    layerPayload["layerId"] = QString::number(layerId);
    layerPayload["name"]    = newName;
 
    QJsonObject fullMessage;
    fullMessage["type"]    = "req.layer.rename";
    fullMessage["payload"] = layerPayload;
 
    QJsonDocument doc(fullMessage);
    m_ws->sendTextMessage(QString::fromUtf8(doc.toJson(QJsonDocument::Compact)));
 
    qDebug() << "Layer rename message sent: layerId=" << layerId << "name=" << newName;
}

// ============================================================================
// Verrouillage des couches et contrôle d'édition
// ============================================================================

bool MainWindow::isLayerEditableByMe(Layer* layer) const
{
    if (!layer || !layer->isLocked()) return true;
    // m_myUserId doit être stocké à la connexion (voir plus bas)
    return layer->lockedByUserId() == m_myUserId;
}

void MainWindow::showLayerLockedWarning(const QString& lockedByUsername)
{
    if (ui->statusbar) {
        ui->statusbar->showMessage(
            QStringLiteral("Couche verrouillée par %1").arg(lockedByUsername), 3000);
    }
}




// ===== UTILITAIRES =====
// ============================================================================
// Caméra, zoom, clavier et branchement WebSocket
// ============================================================================

QPoint MainWindow::screenToWorld(const QPoint& p) const {
    return (m_camera + p / m_zoom).toPoint();
}

void MainWindow::refreshMinimap() {
    if (m_minimap) {
        m_minimap->update();
    }
}

void MainWindow::envoyerTraitEnCours() {
    if (m_pointsTraitCourant.size() < 2) return;

    // On envoie un segment intermédiaire puis on conserve uniquement le dernier
    // point pour que le paquet suivant reste continu visuellement.
    sendPoints(m_pointsTraitCourant);
    m_hasSentChunkDuringCurrentStroke = true;

    QPoint last = m_pointsTraitCourant.last();
    m_pointsTraitCourant.clear();
    m_pointsTraitCourant.append(last);
}

void MainWindow::applyZoomAt(const QPoint& screenPos, double zoomFactor) {
    QPointF worldBefore = m_camera + screenPos / m_zoom;
    m_zoom *= zoomFactor;
    if (m_zoom < 0.1)  m_zoom = 0.1;
    if (m_zoom > 10.0) m_zoom = 10.0;
    m_camera = worldBefore - screenPos / m_zoom;
    updateScaleIndicator();
    update();
}

void MainWindow::wheelEvent(QWheelEvent *event) {
    if (event->modifiers() & Qt::ControlModifier) { //va changer la taille de l'outil
        int currentVal = ui->sliderTaille->value(); //via le sliderTaille, connecté à l'outil

        if (event->angleDelta().y() > 0) {
            ui->sliderTaille->setValue(currentVal + BRUSH_SIZE_INCREMENT);
        } else {
            ui->sliderTaille->setValue(currentVal - BRUSH_SIZE_INCREMENT);
        }

        event->accept();
    }
    else { //va modifier le zoom dezoom minimap
        QPoint mousePos = event->position().toPoint();
        if (!isInMapViewport(mousePos)) {
            event->ignore();
            return;
        }
        QPoint posSurViewport = event->position().toPoint() - QPoint(m_offsetX, m_offsetY);
        double steps  = event->angleDelta().y() / 120.0;
        double factor = std::pow(1.15, steps);
        applyZoomAt(posSurViewport, factor);
        event->accept();
    }
}

void MainWindow::centerOn(const QPointF& worldPos) {
    double viewW = (width()  - m_offsetX) / m_zoom;
    double viewH = (height() - m_offsetY) / m_zoom;
    m_camera.setX(worldPos.x() - viewW / 2.0);
    m_camera.setY(worldPos.y() - viewH / 2.0);
    update();
}

void MainWindow::setWs(QWebSocket *ws) {
    // Rebranche proprement le slot de réception lorsqu'on change de WebSocket.
    if (m_ws == ws) return;
    if (m_ws) m_ws->disconnect(this);
    m_ws = ws;
    if (m_ws) {
        connect(m_ws, &QWebSocket::textMessageReceived, this, &MainWindow::onTextMessageReceived);
    }
}

void MainWindow::keyPressEvent(QKeyEvent *event)
{
    if (event->modifiers() & Qt::ControlModifier) {
        if (event->key() == Qt::Key_Z) {
            sendUndoRequest();
            event->accept();
            return;
        }

        if (event->key() == Qt::Key_C) {
            copySelectedObjects();
            event->accept();
            return;
        }

        if (event->key() == Qt::Key_V) {
            pasteCopiedObjects();
            event->accept();
            return;
        }

        // Ne jamais interpréter Ctrl+... comme un déplacement caméra.
        QMainWindow::keyPressEvent(event);
        return;
    }

    if ((event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace)
        && !(event->modifiers() & Qt::ControlModifier)) {
        deleteSelectedObjects();
        event->accept();
        return;
    }

    double moveAmount = 50.0 / m_zoom;
    QPointF delta(0, 0);

    switch (event->key()) {
        case Qt::Key_Up:    delta.setY(-moveAmount); break;
        case Qt::Key_Down:  delta.setY(+moveAmount); break;
        case Qt::Key_Left:  delta.setX(-moveAmount); break;
        case Qt::Key_Right: delta.setX(+moveAmount); break;
        case Qt::Key_Z:     delta.setY(-moveAmount); break;
        case Qt::Key_S:     delta.setY(+moveAmount); break;
        case Qt::Key_Q:     delta.setX(-moveAmount); break;
        case Qt::Key_D:     delta.setX(+moveAmount); break;
        default:
            QMainWindow::keyPressEvent(event);
            return;
    }

    m_camera += delta;
    update();
}

// ============================================================================
// Gestion du curseur, redimensionnement et drag & drop
// ============================================================================

bool MainWindow::isInMapViewport(const QPoint& pos) const {
    QRect viewport(m_offsetX, m_offsetY, width() - m_offsetX, height() - m_offsetY);
    return viewport.contains(pos);
}

void MainWindow::refreshCursorForPosition(const QPoint& pos) {
    if (!isInMapViewport(pos)) {
        unsetCursor();
        return;
    }

    if (m_interactionMode == InteractionMode::LayerOffset) {
        setCursor(m_isDraggingLayer ? Qt::ClosedHandCursor : Qt::OpenHandCursor);
        return;
    }

    if (m_interactionMode == InteractionMode::ObjectSelection) {
        if (m_isMovingSelectedObjects) {
            setCursor(Qt::ClosedHandCursor);
            return;
        }

        auto* objectLayer = selectedObjectLayer();
        if (objectLayer && !m_selectedObjectIds.isEmpty()) {
            const QPoint worldPos = screenToClampedWorldInMap(pos);
            QRect moveZone = m_objectSelectionRectWorld.normalized();
            const QRect objectBounds = objectLayer->boundingRectForObjects(m_selectedObjectIds);
            if ((moveZone.isValid() && moveZone.contains(worldPos)) || objectBounds.contains(worldPos)) {
                setCursor(Qt::OpenHandCursor);
                return;
            }
        }

        setCursor(Qt::CrossCursor);
        return;
    }

    if (m_selectedSpritePlacementIndex >= 0) {
        setCursor(Qt::CrossCursor);
        return;
    }

    if (!m_mapCursor.pixmap().isNull()) {
        setCursor(m_mapCursor);
    } else {
        setCursor(Qt::CrossCursor);
    }
}

void MainWindow::enterEvent(QEnterEvent *event) {
    refreshCursorForPosition(mapFromGlobal(QCursor::pos()));
    QMainWindow::enterEvent(event);
}

void MainWindow::leaveEvent(QEvent *event) {
    unsetCursor();
    QMainWindow::leaveEvent(event);
}

QRect MainWindow::worldRectToScreenRect(const QRect& worldRect, int paddingPx) const
{
    QRectF screen(
        m_offsetX + (worldRect.x() - m_camera.x()) * m_zoom,
        m_offsetY + (worldRect.y() - m_camera.y()) * m_zoom,
        worldRect.width()  * m_zoom,
        worldRect.height() * m_zoom
    );
    return screen.toAlignedRect().adjusted(-paddingPx, -paddingPx, paddingPx, paddingPx);
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    updateTopToolbarLayout();
    updateLeftPanelLayout();   
    update();
}

QRect MainWindow::strokeDirtyRect(const QPoint& a, const QPoint& b, int brushSize) const
{
    QRect worldRect = QRect(a, b).normalized();
    int pad = brushSize + 4;
    worldRect.adjust(-pad, -pad, pad, pad);
    return worldRectToScreenRect(worldRect, 2);
}


void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasFormat(SPRITE_MIME_TYPE) && isInMapViewport(event->position().toPoint())) {
        event->acceptProposedAction();
        return;
    }

    event->ignore();
}

void MainWindow::dragMoveEvent(QDragMoveEvent *event)
{
    if (event->mimeData()->hasFormat(SPRITE_MIME_TYPE) && isInMapViewport(event->position().toPoint())) {
        event->acceptProposedAction();
        return;
    }

    event->ignore();
}

void MainWindow::dropEvent(QDropEvent *event)
{
    // Le drag & drop transporte uniquement l'index du sprite sélectionné ;
    // l'image réelle est récupérée depuis le SpriteLoader côté client.
    if (!event->mimeData()->hasFormat(SPRITE_MIME_TYPE)) {
        event->ignore();
        return;
    }

    bool ok = false;
    const int spriteIndex = QString::fromUtf8(event->mimeData()->data(SPRITE_MIME_TYPE)).toInt(&ok);
    if (!ok || spriteIndex < 0 || !isInMapViewport(event->position().toPoint())) {
        event->ignore();
        return;
    }

    const QPoint worldPos = screenToClampedWorldInMap(event->position().toPoint());

    if (placeSpriteOnMap(spriteIndex, worldPos)) {
        m_selectedSpritePlacementIndex = spriteIndex;
        sprites.select_sprite(spriteIndex);
        if (m_spriteSelector) {
            m_spriteSelector->setSelectedSprites(sprites.getSelectedIndices());
        }
        m_shapeDrawMode = ShapeDrawMode::None;
        m_isDraggingShape = false;
        updateShapesButtonLabel();
        toolManager.setActiveTool(toolManager.getTools()[0]);
        setInteractionMode(InteractionMode::Brush);
        update_curseur();
        refreshCursorForPosition(event->position().toPoint());
        event->acceptProposedAction();
        return;
    }

    event->ignore();
}

void MainWindow::toggle_sprite_window() {
    if (!m_spriteSelector) return; // Safety check

    // Le dock peut avoir été flotté/déplacé : on le rattache à droite avant
    // de le réafficher pour conserver un comportement cohérent.

    if (m_spriteSelector->isVisible()) {
        m_spriteSelector->hide();
    } else {
        m_spriteSelector->setFloating(false); //rebind to original place
        addDockWidget(Qt::RightDockWidgetArea, m_spriteSelector);

        m_spriteSelector->show();
        m_spriteSelector->raise();
    }
}


// ============================================================================
// PERMISSIONS DE LA PAGE ÉDITEUR
// ============================================================================

bool MainWindow::canEditCurrentProject() const {
    return Permissions::canEditProject(m_myProjectRole);
}

bool MainWindow::canUseEditingTools(Layer* layer) const {
    if (!canEditCurrentProject()) {
        return false;
    }

    if (!layer) {
        return false;
    }

    return isLayerEditableByMe(layer);
}

void  MainWindow::disableEditingTools(){
    bool editable = canEditCurrentProject();

    // outils pixel
    ui->btn_brosse->setEnabled(editable);
    ui->btn_gomme->setEnabled(editable);

    // outils créés dynamiquement
    if (m_btnObjectSelection)
        m_btnObjectSelection->setEnabled(editable);

    if (m_btnLayerOffset)
        m_btnLayerOffset->setEnabled(editable);

    // gestion des couches
    if (ui->btn_addLayer)
        ui->btn_addLayer->setEnabled(editable);

    if (ui->btn_removeLayer)
        ui->btn_removeLayer->setEnabled(editable);
}

