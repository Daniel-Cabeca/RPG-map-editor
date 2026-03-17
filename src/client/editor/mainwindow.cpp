#include "mainwindow.h"
#include "editor/tools/outilbrosse.h"
#include "editor/tools/outilgomme.h"
#include "minimap.h"
#include "./ui_mainwindow.h"
#include "editor/layers/layermanager.h"
#include "editor/layers/layer.h"


#include <QColorDialog>
#include <QAction>
#include <QVector>
#include <QBuffer>
#include <QKeyEvent>
#include <QMimeData>
#include <QtGlobal>

namespace {
constexpr const char* SPRITE_MIME_TYPE = "application/x-rpg-sprite-index";
}

int REFRESH_RATE = 50; //in ms, refresh rate of sending to the server
float BRUSH_SIZE_INCREMENT = 10; //applies to how much the brush will be changed when pressing CTRL+wheel

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    layer_manager.setDefaultSpriteLoader(&sprites);

    // ==== MENU SELECTION DE SPRITES ====
    m_spriteSelector = new sprite_window(this); //pour le sélecteur de sprites
    addDockWidget(Qt::RightDockWidgetArea, m_spriteSelector);
    m_spriteSelector->hide();
    reloadSpriteWindow();
    connect(m_spriteSelector, &sprite_window::spriteSelected, this, [this](int index) {
        this->sprites.select_sprite(index);
        this->m_selectedSpritePlacementIndex = index;
    });
    connect(m_spriteSelector, &sprite_window::spriteDoubleClicked, this, [this](int index) {
        this->sprites.select_sprite(index);
        this->placeSpriteOnMap(index, defaultSpriteDropWorldPos());
    });
    connect(m_spriteSelector, &sprite_window::addSpriteRequested, this, [this]() {
        this->sprites.addSprite();
        this->reloadSpriteWindow();
    });
    setAcceptDrops(true); // Allow the window to receive drops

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
        ui->menubar,
        ui->statusbar,
        ui->sprites,
        ui->slider_espacement
    };

    for (QWidget* w : widgetsUI) {
        if (w) w->setCursor(Qt::ArrowCursor);
    }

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

    auto* backAction = new QAction(QStringLiteral("\u2190 Projets"), this);
    ui->menubar->addAction(backAction);
    connect(backAction, &QAction::triggered, this, &QWidget::close);

    this->setWindowTitle("RPG Layer Editor - Paint App");
    this->setMouseTracking(true);

    if (centralWidget()) {
        enableMouseTrackingRecursively(centralWidget());
    }

    update_curseur();

    Minimap* minimap = new Minimap(&layer_manager, this);
    QVBoxLayout* layout = new QVBoxLayout(ui->minimapContainer);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(minimap);

    // ===== CONNEXIONS OUTILS =====
    connect(ui->btn_brosse, &QPushButton::clicked, this, &MainWindow::choix_brosse);
    connect(ui->btn_gomme,  &QPushButton::clicked, this, &MainWindow::choix_gomme);
    connect(ui->sprites, &QPushButton::clicked, this, &MainWindow::toggle_sprite_window);
    connect(ui->slider_espacement, &QSlider::valueChanged, [this](int value) {
        sprites.setEspacement(value);
    });
    ui->slider_espacement->setValue(static_cast<int>(sprites.getEspacement() * 100));
    connect(ui->sliderTaille, &QSlider::valueChanged, this, [this](int v){
        ui->sizeLabel->setText(QString::number(v) + " px");
        if (toolManager.getActiveTool()) {
            toolManager.getActiveTool()->setTailleCurseur(static_cast<float>(v));
            update_curseur();
        }
    });

    connect(ui->btn_couleur, &QPushButton::clicked, this, &MainWindow::changer_couleur);

    // ===== CONNEXIONS CALQUES =====
    connect(ui->btn_addLayer,    &QPushButton::clicked, this, &MainWindow::onAddLayer);
    connect(ui->btn_removeLayer, &QPushButton::clicked, this, &MainWindow::onRemoveLayer);

    connect(ui->layerList, &QListWidget::itemClicked,  this, &MainWindow::onLayerClicked);
    connect(ui->layerList, &QListWidget::itemChanged,  this, &MainWindow::onLayerVisibilityChanged);

    m_timerReseau = new QTimer(this);
    m_timerReseau->setInterval(REFRESH_RATE);
    connect(m_timerReseau, &QTimer::timeout, this, &MainWindow::envoyerTraitEnCours);

    updateLayerDisplay();
}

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

    QPixmap pixmap(d + 4, d + 4);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(Qt::red, 1));
    painter.drawEllipse(0, 0, d + 2, d + 2);
    painter.end();

    m_mapCursor = QCursor(pixmap, (d + 4) / 2, (d + 4) / 2);
    refreshCursorForPosition(mapFromGlobal(QCursor::pos()));
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::reloadSpriteWindow()
{
    if (!m_spriteSelector) {
        return;
    }

    m_spriteSelector->clear_sprites();
    for (const QImage& sprite : sprites.getSprites()) {
        m_spriteSelector->add_sprite(sprite);
    }
}

QPoint MainWindow::clampWorldToMap(const QPoint& worldPos) const
{
    return QPoint(
        qBound(0, worldPos.x(), getMapWidth() - 1),
        qBound(0, worldPos.y(), getMapHeight() - 1)
    );
}

QPoint MainWindow::defaultSpriteDropWorldPos() const
{
    const QPoint localCursor = mapFromGlobal(QCursor::pos());
    if (isInMapViewport(localCursor)) {
        const QPoint posSurViewport = localCursor - QPoint(m_offsetX, m_offsetY);
        return clampWorldToMap(screenToWorld(posSurViewport));
    }

    const QPoint viewportCenter((width() - m_offsetX) / 2, (height() - m_offsetY) / 2);
    return clampWorldToMap(screenToWorld(viewportCenter));
}

ObjectLayer* MainWindow::ensureActiveObjectLayer()
{
    if (auto* objectLayer = dynamic_cast<ObjectLayer*>(layer_manager.getActiveLayer())) {
        return objectLayer;
    }

    ObjectLayer* objectLayer = layer_manager.createObjectLayer(&sprites, "", getMapWidth(), getMapHeight());
    updateLayerDisplay();
    sendMsgLayer("create", objectLayer->getId(), objectLayer->getName(), LayerType::Object);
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
    sendMsgLayer("create", pixelLayer->getId(), pixelLayer->getName(), LayerType::Pixel);
    return pixelLayer;
}

bool MainWindow::placeSpriteOnMap(int spriteIndex, const QPoint& worldPos)
{
    sprites.select_sprite(spriteIndex);

    ObjectLayer* objectLayer = ensureActiveObjectLayer();
    if (!objectLayer) {
        return false;
    }

    const QPoint clampedPos = clampWorldToMap(worldPos);
    const int spriteSize = qMax(1, ui->sliderTaille->value());

    if (!objectLayer->placeSpriteAt(spriteIndex, clampedPos, spriteSize)) {
        return false;
    }

    update();
    sendSpritePlacement(objectLayer->getId(), spriteIndex, clampedPos, spriteSize);
    return true;
}

void MainWindow::sendSpritePlacement(int layerId, int spriteIndex, const QPoint& worldPos, int penWidth)
{
    if (!m_ws || !m_ws->isValid()) {
        return;
    }

    QJsonObject payload;
    payload["layerId"] = QString::number(layerId);
    payload["spriteIndex"] = spriteIndex;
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

    QJsonObject message;
    message["type"] = "req.object.sprite.place";
    message["payload"] = payload;

    m_ws->sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
}


bool MainWindow::tryPlaceSelectedSpriteAt(const QPoint& screenPos)
{
    if (m_selectedSpritePlacementIndex < 0 || !isInMapViewport(screenPos)) {
        return false;
    }

    const QPoint posSurViewport = screenPos - QPoint(m_offsetX, m_offsetY);
    const QPoint worldPos = clampWorldToMap(screenToWorld(posSurViewport));

    m_timerReseau->stop();
    m_pointsTraitCourant.clear();
    m_hasSentChunkDuringCurrentStroke = false;

    return placeSpriteOnMap(m_selectedSpritePlacementIndex, worldPos);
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

    auto* objectLayer = dynamic_cast<ObjectLayer*>(layer_manager.getLayer(layerId));
    if (!objectLayer) {
        return;
    }

    const QPoint targetPos = clampWorldToMap(QPoint(x, y));

    bool placed = false;
    if (!imageBase64.isEmpty()) {
        const QByteArray pngBytes = QByteArray::fromBase64(imageBase64.toLatin1());
        QImage image;
        image.loadFromData(pngBytes, "PNG");
        placed = objectLayer->placeSpriteImageAt(image, targetPos, size);
    }

    if (!placed && spriteIndex >= 0) {
        placed = objectLayer->placeSpriteAt(spriteIndex, targetPos, size);
    }

    if (placed) {
        update();
    }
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
    if (event->button() != Qt::LeftButton) {
        return;
    }

    if (tryPlaceSelectedSpriteAt(event->pos())) {
        return;
    }

    outil* currentTool  = toolManager.getActiveTool();
    Layer* activeLayer = layer_manager.getActiveLayer();

    if (currentTool && activeLayer) {
        if (event->pos().x() >= m_offsetX && event->pos().y() >= m_offsetY) {
            QPoint posSurViewport = event->pos() - QPoint(m_offsetX, m_offsetY);
            QPoint worldPos = screenToWorld(posSurViewport);

            if (worldPos.x() >= 0 && worldPos.x() < 1500 &&
                worldPos.y() >= 0 && worldPos.y() < 1500) {

                m_pointsTraitCourant.clear();
                m_hasSentChunkDuringCurrentStroke = false;

                m_timerReseau->start();

                currentTool->setDernierePosition(worldPos);
                currentTool->appliquer(worldPos, *activeLayer);

                m_pointsTraitCourant.append(worldPos);

                int brushSize = static_cast<int>(currentTool->getTailleCurseur());
                update(strokeDirtyRect(worldPos, worldPos, brushSize));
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

    if ((event->buttons() & Qt::LeftButton) && m_selectedSpritePlacementIndex >= 0) {
        return;
    }

    if (event->buttons() & Qt::LeftButton) {
        outil* currentTool  = toolManager.getActiveTool();
        Layer* activeLayer = layer_manager.getActiveLayer();

        if (currentTool && activeLayer) {
            if (event->pos().x() >= m_offsetX && event->pos().y() >= m_offsetY) {
                QPoint posSurViewport = event->pos() - QPoint(m_offsetX, m_offsetY);
                QPoint worldPos = screenToWorld(posSurViewport);

                if (worldPos.x() >= 0 && worldPos.x() < 1500 &&
                    worldPos.y() >= 0 && worldPos.y() < 1500) {

                    QPoint prevWorld = m_pointsTraitCourant.isEmpty()
                                       ? worldPos : m_pointsTraitCourant.last();
                    currentTool->appliquer(worldPos, *activeLayer);

                    if (m_pointsTraitCourant.isEmpty() ||
                        m_pointsTraitCourant.last() != worldPos) {
                        m_pointsTraitCourant.append(worldPos);
                    }

                    int brushSize = static_cast<int>(currentTool->getTailleCurseur());
                    update(strokeDirtyRect(prevWorld, worldPos, brushSize));
                }
            }
        }
    }
}

void MainWindow::mouseReleaseEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        m_timerReseau->stop();

        bool shouldSendFinal =
            (!m_pointsTraitCourant.isEmpty() && !m_hasSentChunkDuringCurrentStroke) ||
            (m_pointsTraitCourant.size() >= 2);

        if (shouldSendFinal) {
            sendPoints(m_pointsTraitCourant);
        }

        m_pointsTraitCourant.clear();
        m_hasSentChunkDuringCurrentStroke = false;

        refreshCursorForPosition(event->pos());
    }
}

void MainWindow::paintEvent(QPaintEvent *event) {
    QPainter painter(this);

    painter.fillRect(rect(), QColor("#2b2d31"));

    QRectF viewport(m_offsetX, m_offsetY, width() - m_offsetX, height() - m_offsetY);
    QRect exposed = event->rect().intersected(viewport.toRect());
    if (exposed.isEmpty()) return;
    painter.fillRect(viewport, QColor("#1c1e21"));

    painter.setClipRect(viewport);

    painter.save();
    painter.translate(m_offsetX, m_offsetY);
    painter.scale(m_zoom, m_zoom);
    painter.translate(-m_camera);

    QRectF exposedWorld(
        m_camera.x() + (exposed.x() - m_offsetX) / m_zoom,
        m_camera.y() + (exposed.y() - m_offsetY) / m_zoom,
        exposed.width()  / m_zoom,
        exposed.height() / m_zoom
    );

    QRectF documentRect(0, 0, 1500, 1500);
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
        pC.fillRect(0,  0,  16, 16, QColor(210, 210, 210));
        pC.fillRect(16, 16, 16, 16, QColor(210, 210, 210));
        pC.end();
        checkerInit = true;
    }
    painter.fillRect(clippedWorld, QBrush(checker));

    for (Layer* layer : layer_manager.getLayers()) {
        if (layer && layer->isVisible()) {
            painter.drawImage(clippedWorld, layer->getImage(), clippedWorld);
        }
    }

    painter.setPen(QPen(Qt::red, 2.0 / m_zoom));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(documentRect);

    painter.restore();
}

void MainWindow::choix_brosse() {
    m_selectedSpritePlacementIndex = -1;
    sprites.clear_selection();
    ensureActivePixelLayer();
    updateLayerDisplay();

    toolManager.setActiveTool(toolManager.getTools()[0]);
    int tailleActuelle = static_cast<int>(toolManager.getActiveTool()->getTailleCurseur());
    ui->sliderTaille->setValue(tailleActuelle);
    update_curseur();
}

void MainWindow::choix_gomme() {
    m_selectedSpritePlacementIndex = -1;
    sprites.clear_selection();
    ensureActivePixelLayer();
    updateLayerDisplay();

    toolManager.setActiveTool(toolManager.getTools()[1]);
    int tailleActuelle = static_cast<int>(toolManager.getActiveTool()->getTailleCurseur());
    ui->sliderTaille->setValue(tailleActuelle);
    update_curseur();
}

void MainWindow::changer_couleur() {
    outil* currentTool = toolManager.getActiveTool();
    if (outilbrosse* brosse = dynamic_cast<outilbrosse*>(currentTool)) {
        QColor nouvelle = QColorDialog::getColor(brosse->getCouleur(), this);
        if (nouvelle.isValid()) {
            brosse->setCouleur(nouvelle);
        }
    }
}

void MainWindow::changer_taille(int valeur) {
    outil* currentTool = toolManager.getActiveTool();
    if (currentTool) {
        currentTool->setTailleCurseur(static_cast<float>(valeur));
    }
}

// ===== CALQUES UI =====

void MainWindow::updateLayerDisplay()
{
    ui->layerList->blockSignals(true);
    ui->layerList->clear();

    Layer* activeLayer    = layer_manager.getActiveLayer();
    const auto& layers     = layer_manager.getLayers();

    for (int i = layers.size() - 1; i >= 0; --i) {
        Layer* layer = layers[i];
        if (!layer) continue;

        QListWidgetItem* item = new QListWidgetItem();
        item->setData(Qt::UserRole, layer->getId());

        QString itemText = (layer->isVisible() ? "\U0001F441\uFE0F " : "\U0001F6AB ") + layer->getName();
        item->setText(itemText);

        ui->layerList->addItem(item);

        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(layer->isVisible() ? Qt::Checked : Qt::Unchecked);

        if (layer == activeLayer) {
            item->setBackground(QColor(52, 152, 219));
            item->setForeground(QColor(255, 255, 255));
            ui->layerList->setCurrentItem(item);
        } else {
            item->setBackground(QColor(140, 140, 140));
            item->setForeground(QColor(230, 220, 220));
        }
    }

    if (activeLayer) {
        ui->layerInfoLabel->setText(
            QString("\U0001F4CD Calque actif:\n%1\n\nID: %2\nVisible: %3")
                .arg(activeLayer->getName())
                .arg(activeLayer->getId())
                .arg(activeLayer->isVisible() ? "Oui" : "Non")
        );
    }

    ui->layerList->blockSignals(false);
}

// ================================================================
// LAYERS — CREATION
// ================================================================
void MainWindow::onAddLayer()
{
    
    Layer* newLayer = layer_manager.createPixelLayer();
    int layerId = newLayer->getId();
    LayerType layerType = newLayer->getType();


    sendMsgLayer("create", layerId, newLayer->getName(), layerType);

    // if (m_ws && m_ws->isValid() && newLayer) {
    //     QJsonObject payload;
    //     payload["layerId"] = QString::number(newLayer->getId());
    //     payload["name"]    = newLayer->getName();

    //     QJsonObject msg;
    //     msg["type"]    = "req.layer.create";
    //     msg["payload"] = payload;

    //     m_ws->sendTextMessage(QJsonDocument(msg).toJson(QJsonDocument::Compact));
    // }

    updateLayerDisplay();
    update();
}

void MainWindow::onRemoveLayer()
{
    int row = ui->layerList->currentRow();
    if (row >= 0) {
        QListWidgetItem* item = ui->layerList->item(row);
        int layerId = item->data(Qt::UserRole).toInt();

        layer_manager.removeLayer(layerId);
        sendMsgLayer("delete", layerId, "", LayerType::unknown);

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

void MainWindow::onLayerVisibilityChanged(QListWidgetItem* item)
{
    if (!item) return;
    int layerId = item->data(Qt::UserRole).toInt();
    layer_manager.toggleLayerVisibility(layerId);
    updateLayerDisplay();
    update();
}

// ===== RESEAU — ENVOI =====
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
    QString shapeStr = "round";

    if (outilbrosse* b = dynamic_cast<outilbrosse*>(outil_actuel)) {
        brushObj["type"] = "brush";
        QColor c = b->getCouleur();
        colorObj["r"] = c.red();
        colorObj["g"] = c.green();
        colorObj["b"] = c.blue();
        colorObj["a"] = c.alphaF();
        Qt::PenCapStyle cap = b->getShape();
        if      (cap == Qt::SquareCap) shapeStr = "square";
        else if (cap == Qt::FlatCap)   shapeStr = "flat";
    } else if (outilgomme* e = dynamic_cast<outilgomme*>(outil_actuel)) {
        brushObj["type"] = "eraser";
        colorObj["r"] = 0; colorObj["g"] = 0; colorObj["b"] = 0; colorObj["a"] = 1.0;
        EraserShape shape = e->getShape();
        if      (shape == EraserShape::Square) shapeStr = "square";
        else if (shape == EraserShape::Line)   shapeStr = "line";
        else                                   shapeStr = "circle";
    } else {
        return;
    }

    brushObj["shape"] = shapeStr;

    QJsonObject strokePayload;
    strokePayload["layerId"] = QString::number(activeLayer->getId());
    strokePayload["points"]  = pointsArray;
    strokePayload["color"]   = colorObj;
    strokePayload["brush"]   = brushObj;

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

    const QVariantList pointsList = strokeData["points"].toList();
    if (pointsList.isEmpty()) return;

    QPen pen(brushColor);
    pen.setWidth(brushSize);
    pen.setJoinStyle(Qt::RoundJoin);
    if      (shapeStr == "square") pen.setCapStyle(Qt::SquareCap);
    else if (shapeStr == "flat")   pen.setCapStyle(Qt::FlatCap);
    else                           pen.setCapStyle(Qt::RoundCap);

    bool hasPrev = false;
    QPoint prev;

    for (const QVariant& ptVar : pointsList) {
        QVariantMap ptMap = ptVar.toMap();
        QPoint p(ptMap["x"].toInt(), ptMap["y"].toInt());
        QPoint p0 = hasPrev ? prev : p;

        if (brushType == "eraser") {
            targetLayer->supprimer(p0, p, static_cast<float>(brushSize));
        } else {
            targetLayer->dessiner(p0, p, pen);
        }

        prev = p;
        hasPrev = true;
    }

    update();
}

// ================================================================
// RESEAU — MESSAGES ENTRANTS
// (correction : gestion des events layer.create / evt.layer.created)
// ================================================================

void MainWindow::onTextMessageReceived(const QString &message) {
    QJsonDocument doc = QJsonDocument::fromJson(message.toUtf8());
    if (!doc.isObject()) return;

    QVariantMap data    = doc.toVariant().toMap();
    QString type        = data["type"].toString();
    QVariantMap payload = data["payload"].toMap();

    // ---- Strokes en temps réel (depuis un autre client) ----
    if (type == "evt.pixel.stroke.applied") {
        receivePoints(payload);
    }
    // ---- Historique au join : strokes sauvegardés en DB ----
    else if (type == "pixel.brush.stroke") {
        receivePoints(payload);
    }
    else if (type == "object.sprite.place" || type == "evt.object.sprite.placed") {
        receiveSpritePlacement(payload);
    }
    // ---- Historique au join : layer créé avant notre arrivée ----
    // ---- OU Temps réel : un autre client vient de créer un layer ----
    else if (type == "layer.create" || type == "evt.layer.created") {
        int layerId    = payload["layerId"].toString().toInt();
        QString name   = payload.value("name", "Layer " + QString::number(layerId)).toString();
        LayerType layerType = stringToLayerType(payload["layerType"].toString());

        if (!layer_manager.getLayer(layerId)) {
            layer_manager.createLayerWithId(layerType, layerId, name);

            updateLayerDisplay();
            update();
        }
    }
}

//====================================================

// ENVOI AU SERVEUR : Création d'un layer
void MainWindow::sendMsgLayer(const QString& action, int layerId, const QString& layerName, LayerType layerType) 
{
    if (!m_ws || !m_ws->isValid() || action != "create") {
        return;
    }

    QJsonObject layerPayload;
    layerPayload["layerId"] = QString::number(layerId);
    layerPayload["name"] = layerName;
    layerPayload["layerType"] = layerTypeToString(layerType);

    QJsonObject fullMessage;
    fullMessage["type"] = "req.layer.create";
    fullMessage["payload"] = layerPayload;

    QJsonDocument doc(fullMessage);
    m_ws->sendTextMessage(QString::fromUtf8(doc.toJson(QJsonDocument::Compact)));

    qDebug() << "Layer create message sent: layerId=" << layerId
             << "layerType=" << layerTypeToString(layerType);
}


//RÉCEPTION MSG DU SERVEUR : Quelqu'un d'autre a créé/supprimé un layer
void MainWindow::receiveMsgLayer(const QVariantMap& layerData) 
{
    if (layerData.isEmpty()) return;

    QString action = layerData["action"].toString();
    int layerId = layerData.value("layerId", -1).toInt();
    QString layerName = layerData.value("layerName", "New Layer").toString();
    LayerType layerType = stringToLayerType(layerData["layerType"].toString());

    qDebug() << "Received layer message:" << action << "layerId=" << layerId;

    if (action == "create") 
    {
        if (layer_manager.getLayer(layerId)) {
            qDebug() << "Layer" << layerId << "already exists !";
            return;
        }

        // Créer le layer avec l'ID imposé et le type correct
        layer_manager.createLayerWithId(layerType, layerId, layerName);
        qDebug() << " Layer created:" << layerName << "with ID" << layerId;
        
        updateLayerDisplay();
        update();
    }
    else if (action == "delete") 
    {
        if (layer_manager.getLayer(layerId)) {
            qDebug() << "Layer" << layerId << "already exists !";
            return;
        }

        layer_manager.removeLayer(layerId);
        qDebug() << " Layer deleted: ID" << layerId;
        
        updateLayerDisplay();
        update();
    }
}


// ===== UTILITAIRES =====

QPoint MainWindow::screenToWorld(const QPoint& p) const {
    return (m_camera + p / m_zoom).toPoint();
}

void MainWindow::envoyerTraitEnCours() {
    if (m_pointsTraitCourant.size() < 2) return;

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
    if (m_ws == ws) return;
    if (m_ws) m_ws->disconnect(this);
    m_ws = ws;
    if (m_ws) {
        connect(m_ws, &QWebSocket::textMessageReceived, this, &MainWindow::onTextMessageReceived);
    }
}

void MainWindow::keyPressEvent(QKeyEvent *event)
{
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

bool MainWindow::isInMapViewport(const QPoint& pos) const {
    QRect viewport(m_offsetX, m_offsetY, width() - m_offsetX, height() - m_offsetY);
    return viewport.contains(pos);
}

void MainWindow::refreshCursorForPosition(const QPoint& pos) {
    if (isInMapViewport(pos) && !m_mapCursor.pixmap().isNull()) {
        setCursor(m_mapCursor);
    } else {
        unsetCursor();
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

    const QPoint posSurViewport = event->position().toPoint() - QPoint(m_offsetX, m_offsetY);
    const QPoint worldPos = clampWorldToMap(screenToWorld(posSurViewport));

    if (placeSpriteOnMap(spriteIndex, worldPos)) {
        event->acceptProposedAction();
        return;
    }

    event->ignore();
}

void MainWindow::toggle_sprite_window() {
    if (!m_spriteSelector) return; // Safety check

    if (m_spriteSelector->isVisible()) {
        m_spriteSelector->hide();
    } else {
        m_spriteSelector->setFloating(false); //rebind to original place
        addDockWidget(Qt::RightDockWidgetArea, m_spriteSelector);

        m_spriteSelector->show();
        m_spriteSelector->raise();
    }
}

