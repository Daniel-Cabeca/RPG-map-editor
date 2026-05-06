#include "editor/mainwindow.h"

#include "editor/tools/outilbrosse.h"
#include "editor/tools/outilgomme.h"
#include "editor/tools/outilremplissage.h"
#include "ui_mainwindow.h"
#include "editor/mainwindow.h"

#include <QActionGroup>
#include <QCursor>
#include <QMenu>
#include <QMenuBar>
#include <QPainter>
#include <QSizePolicy>

namespace {

QString brushShapeName(StrokeShape shape)
{
    switch (shape) {
    case StrokeShape::Square:  return QStringLiteral("Carrée");
    case StrokeShape::Diamond: return QStringLiteral("Losange");
    case StrokeShape::Round:
    default:                   return QStringLiteral("Ronde");
    }
}

} // namespace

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
    constexpr int minimapH  = 220;   // hauteur fixe minimap + boutons zoom/dézoom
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
    const bool enabled = canEditCurrentProject() && brushMode && brosse != nullptr;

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
    m_btnLayerOffset     = new QPushButton(QStringLiteral("⤢ Décalage"), this);
    m_btnFill            = new QPushButton(QStringLiteral("🪣 Remplissage"), this);
    decorateButton(m_btnObjectSelection);
    decorateButton(m_btnLayerOffset);
    decorateButton(m_btnFill);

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
        ui->horizontalLayout->insertWidget(2, m_btnFill);
        const int eraserIndex = ui->horizontalLayout->indexOf(ui->btn_gomme);
        if (eraserIndex >= 0) {
            ui->horizontalLayout->insertWidget(eraserIndex + 1, m_btnShapes);
        } else {
            ui->horizontalLayout->addWidget(m_btnShapes);
        }
    }

    connect(m_btnObjectSelection, &QPushButton::clicked, this, &MainWindow::choix_selection_objets);
    connect(m_btnLayerOffset, &QPushButton::clicked, this, &MainWindow::choix_layer_offset);
    connect(m_btnFill, &QPushButton::clicked, this, &MainWindow::choix_remplissage);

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
    if (m_btnFill)
        m_btnFill->setChecked(m_interactionMode == InteractionMode::Fill);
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

void MainWindow::setInteractionMode(InteractionMode mode) {
    const bool leavingObjectSelection =
        m_interactionMode == InteractionMode::ObjectSelection
        && mode != InteractionMode::ObjectSelection;

    if (leavingObjectSelection && !m_objectSelectionTool.isMoving()) {
        m_objectSelectionTool.clear();
    }

    m_interactionMode = mode;
    updateModeButtons();
    updateBrushOpacityControls();
    refreshCursorForPosition(mapFromGlobal(QCursor::pos()));

    if (leavingObjectSelection) {
        update();
    }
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
void MainWindow::updateFillButtonState() {
    if (!m_btnFill) return;

    // Le bouton est activé uniquement si on peut éditer ET que le calque est de type Objet
    Layer* activeLayer = layer_manager.getActiveLayer();
    bool canFill = canEditCurrentProject() && (dynamic_cast<ObjectLayer*>(activeLayer) != nullptr);

    m_btnFill->setEnabled(canFill);

    if (!canFill) {
        m_btnFill->setStyleSheet(
            "QPushButton:disabled { "
            "background-color: #3f434a; "
            "color: #777; "
            "border: 1px solid #444; "
            "border-radius: 4px; "
            "}"
        );
    } else {
        //on remet le style normal
        m_btnFill->setStyleSheet(
            "QPushButton { padding: 4px 8px; }"
            "QPushButton:checked { "
            "background-color: #3498db; "
            "color: white; "
            "border: 1px solid #1d6fa5; "
            "border-radius: 4px; "
            "font-weight: 600; "
            "}"
        );
    }
}
void MainWindow::update_curseur() {
    outil* currentTool = toolManager.getActiveTool();
    if (!currentTool) return;

    int d = static_cast<int>(currentTool->getTailleCurseur() * m_zoom);
    if (d < 2) d = 2;

    StrokeShape cursorShape = m_brushShape;
    if (auto* brush = dynamic_cast<outilbrosse*>(currentTool)) {
        cursorShape = brush->getShape();
    } else if (auto* eraser = dynamic_cast<outilgomme*>(currentTool)) {
        cursorShape = eraser->getShape();
    }
    else if (dynamic_cast<outilremplissage*>(currentTool)) {
        m_mapCursor = QCursor(Qt::ArrowCursor);
        refreshCursorForPosition(mapFromGlobal(QCursor::pos()));
        return; 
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

// permet de blocker les boutons de la barre d'outils en fonction de la permission
void MainWindow::updateEditingPerms()
{
    bool blocked = !canEditCurrentProject();

    // outils pixel
    setViewerBlockedStyle(ui->btn_brosse, blocked);
    setViewerBlockedStyle(ui->btn_gomme, blocked);
    setViewerBlockedStyle(m_btnShapes, blocked);
    if(ui->btn_couleur) ui->btn_couleur->setVisible(!blocked);                  // supprimer le bouton pour qu'il n'aparaisse pas si on ne peut pas modifier le projet

    // gestion des couches
    setViewerBlockedStyle(ui->btn_addLayer, blocked);
    setViewerBlockedStyle(ui->btn_removeLayer, blocked);
    setViewerBlockedStyle(m_btnLayerOffset, blocked);
    setViewerBlockedStyle(m_btnOffsetReset, blocked);
    // setViewerBlockedStyle(ui->btn_layerUp, blocked);
    // setViewerBlockedStyle(ui->btn_layerDown, blocked);

    //gestion des objets
    setViewerBlockedStyle(m_btnObjectSelection, blocked);
    if (ui->sprites) ui->sprites->setVisible(!blocked);                         //if () pour check pour nullptr si bouton pas encore construit
    if (ui->slider_espacement) ui->slider_espacement->setVisible(!blocked);
    if (m_btnFill) m_btnFill->setVisible(!blocked);
    

    // parametre d'outils
    if (ui->sliderTaille) ui->sliderTaille->setVisible(!blocked);
    if (ui->sliderOpacite) ui->sliderOpacite->setVisible(!blocked);
    if (ui->opacityTitleLabel) ui->opacityTitleLabel->setVisible(!blocked);
    if (ui->opacityLabel) ui->opacityLabel->setVisible(!blocked);

    //dans le cas ou un editeur perd ses permissions en editant:
    if (blocked) {
        m_isDraggingLayer = false;
        m_isObjectBrushStroke = false;
        m_isObjectEraserStroke = false;
        m_isDraggingShape = false;
        m_pointsTraitCourant.clear();
        update_curseur();
    }
}
//helper updateEditingPerms, permet de bloquer un bouton en fonction de la permission
void MainWindow::setViewerBlockedStyle(QWidget* w, bool blocked) {
    if (!w) return;

    w->setEnabled(!blocked);

    if (blocked) {
        w->setStyleSheet(
            "QPushButton:disabled, QToolButton:disabled {"
            "  color: #9a9a9a;"
            "  background-color: #3f434a;"
            "  border: 1px solid #555a63;"
            "}"
        );
    } 
    else {
        w->setStyleSheet("");
    }
}