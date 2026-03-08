#include "mainwindow.h"
#include "./ui_mainwindow.h"
#include "outilbrosse.h"
#include "outilgomme.h"
#include "minimap.h"

#include <QColorDialog>
#include <QAction>
#include <QVector>
#include <QKeyEvent>
#include <QtGlobal>


int REFRESH_RATE = 50; //refresh rate de la synchronisation en ms

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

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
    ui->statusbar
    };

    for (QWidget* w : widgetsUI) {
        if (w) w->setCursor(Qt::ArrowCursor);
    }

    // Raccourcis pour faire marcher flèches directionnelles et ZQSD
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

    // Revenir au menu des projets.
    auto* backAction = new QAction(QStringLiteral("← Projets"), this);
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
    connect(ui->btn_gomme, &QPushButton::clicked, this, &MainWindow::choix_gomme);

    connect(ui->sliderTaille, &QSlider::valueChanged, this, [this](int v){
        ui->sizeLabel->setText(QString::number(v) + " px");
        if(toolManager.getActiveTool()) {
            toolManager.getActiveTool()->setTailleCurseur(static_cast<float>(v));
            update_curseur();
        }
    });

    connect(ui->btn_couleur, &QPushButton::clicked, this, &MainWindow::changer_couleur);

    // ===== CONNEXIONS CALQUES =====
    connect(ui->btn_addLayer, &QPushButton::clicked, this, &MainWindow::onAddLayer);
    connect(ui->btn_removeLayer, &QPushButton::clicked, this, &MainWindow::onRemoveLayer);

    connect(ui->layerList, &QListWidget::itemClicked, this, &MainWindow::onLayerClicked);

    connect(ui->layerList, &QListWidget::itemChanged, this, &MainWindow::onLayerVisibilityChanged);


    m_timerReseau = new QTimer(this); //timer pour refresh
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

QRect MainWindow::calculateBoundingRect(const QVector<QPoint>& points) {
    if (points.isEmpty()) {
        return QRect();
    }

    int minX = points[0].x();
    int maxX = points[0].x();
    int minY = points[0].y();
    int maxY = points[0].y();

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
    if (event->button() == Qt::LeftButton) {
        outil* currentTool = toolManager.getActiveTool();
        Couche* couche_active = layer_manager.getActiveLayer();

        if (currentTool && couche_active) {
            int offsetX = m_offsetX;
            int offsetY = m_offsetY;

            if (event->pos().x() >= offsetX && event->pos().y() >= offsetY) {
                QPoint posSurViewport = event->pos() - QPoint(offsetX, offsetY);
                QPoint worldPos = screenToWorld(posSurViewport);

                if (worldPos.x() >= 0 && worldPos.x() < 1500 && worldPos.y() >= 0 && worldPos.y() < 1500) {

                    m_pointsTraitCourant.clear();
                    m_hasSentChunkDuringCurrentStroke = false;

                    m_timerReseau->start();

                    currentTool->setDernierePosition(worldPos);

                    // Dessin local immédiat (pour feedback visuel)
                    currentTool->appliquer(worldPos, *couche_active);

                    // On stocke la trajectoire (pas les pixels modifiés)
                    m_pointsTraitCourant.append(worldPos);
                    int brushSize = static_cast<int>(currentTool->getTailleCurseur());
                    update(strokeDirtyRect(worldPos, worldPos, brushSize));
                }
            }
        }
    }
}

void MainWindow::mouseMoveEvent(QMouseEvent *event) {
    refreshCursorForPosition(event->pos());
    
    if (event->buttons() & Qt::LeftButton) {
        outil* currentTool = toolManager.getActiveTool();
        Couche* activeLayer = layer_manager.getActiveLayer();

        if (currentTool && activeLayer) {
            int offsetX = m_offsetX;
            int offsetY = m_offsetY;


            if (event->pos().x() >= offsetX && event->pos().y() >= offsetY) {
                QPoint posSurViewport = event->pos() - QPoint(offsetX, offsetY);
                QPoint worldPos = screenToWorld(posSurViewport);

                if (worldPos.x() >= 0 && worldPos.x() < 1500 && worldPos.y() >= 0 && worldPos.y() < 1500) {
                    QPoint prevWorld = m_pointsTraitCourant.isEmpty() ? worldPos : m_pointsTraitCourant.last();
                    currentTool->appliquer(worldPos, *activeLayer);

                    // On stocke uniquement la trajectoire de la souris
                    if (m_pointsTraitCourant.isEmpty() || m_pointsTraitCourant.last() != worldPos) {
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

        // Envoi final :
        // - si aucun chunk n'a été envoyé -> on envoie même un seul point (clic simple)
        // - si des chunks ont déjà été envoyés -> on envoie seulement s'il reste >= 2 points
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

    int offsetX = m_offsetX;
    int offsetY = m_offsetY;

    // 1. Fond global (menus)
    painter.fillRect(rect(), QColor("#2b2d31"));

    // 2. Le Viewport
    QRectF viewport(offsetX, offsetY, width() - offsetX, height() - offsetY);
    QRect exposed = event->rect().intersected(viewport.toRect());
    if (exposed.isEmpty()) return;
    painter.fillRect(viewport, QColor("#1c1e21"));

    painter.setClipRect(viewport);

    painter.save();
    painter.translate(offsetX, offsetY);
    painter.scale(m_zoom, m_zoom);
    painter.translate(-m_camera);

    QRectF exposedWorld(
    m_camera.x() + (exposed.x() - offsetX) / m_zoom,
    m_camera.y() + (exposed.y() - offsetY) / m_zoom,
    exposed.width() / m_zoom,
    exposed.height() / m_zoom
    );

    QRectF documentRect(0, 0, 1500, 1500);
    QRectF clippedWorld = exposedWorld.intersected(documentRect);
    if (clippedWorld.isEmpty()) {
        painter.restore();
        return;
    }

    // Génération d'un motif de damier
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

    // 4. On dessine tes calques
    for (Couche* couche : layer_manager.getLayers()) {
        if (couche && couche->isVisible()) {
            painter.drawImage(clippedWorld, couche->getImage(), clippedWorld);
        }
    }

    painter.setPen(QPen(Qt::red, 2.0 / m_zoom));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(documentRect);

    painter.restore();
}
void MainWindow::choix_brosse() {
    toolManager.setActiveTool(toolManager.getTools()[0]);  // Index 0 = Brosse


    int tailleActuelle = static_cast<int>(toolManager.getActiveTool()->getTailleCurseur());
    ui->sliderTaille->setValue(tailleActuelle);

    update_curseur();
}

void MainWindow::choix_gomme() {
    toolManager.setActiveTool(toolManager.getTools()[1]);  // Index 1 = Gomme


    int tailleActuelle = static_cast<int>(toolManager.getActiveTool()->getTailleCurseur());
    ui->sliderTaille->setValue(tailleActuelle);

    update_curseur();
}

void MainWindow::changer_couleur() {
    outil* currentTool = toolManager.getActiveTool();

    if (outilbrosse* brosse = dynamic_cast<outilbrosse*>(currentTool)) {
        QColor nouvelle = QColorDialog::getColor(brosse->getCouleur(), this);
        if (nouvelle.isValid()) {
            brosse->setCouleur(nouvelle);  // ✅ Stocker dans la brosse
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

    Couche* activeLayer = layer_manager.getActiveLayer();
    const auto& layers = layer_manager.getLayers();

    for (int i = layers.size() - 1; i >= 0; --i) {
        Couche* couche = layers[i];
        if (!couche) continue;

        QListWidgetItem* item = new QListWidgetItem();
        item->setData(Qt::UserRole, couche->getId());

        QString itemText = (couche->isVisible() ? "👁️ " : "🚫 ") + couche->getName();
        item->setText(itemText);

        ui->layerList->addItem(item);

        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(couche->isVisible() ? Qt::Checked : Qt::Unchecked);

        if (couche == activeLayer) {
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
            QString("📍 Calque actif:\n%1\n\nID: %2\nVisible: %3")
                .arg(activeLayer->getName())
                .arg(activeLayer->getId())
                .arg(activeLayer->isVisible() ? "Oui" : "Non")
            );
    }

    ui->layerList->blockSignals(false);
}

void MainWindow::onAddLayer()
{
    layer_manager.createLayer();  // LayerManager => logique
    updateLayerDisplay();  // updateLayerDisplay => l'affichage des layers
    update();
}

void MainWindow::onRemoveLayer()
{
    int row = ui->layerList->currentRow();
    if (row >= 0) {
        QListWidgetItem* item = ui->layerList->item(row);
        int layerId = item->data(Qt::UserRole).toInt();
        layer_manager.removeLayer(layerId);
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

void MainWindow::sendPoints(const QVector<QPoint>& points) {

    if (!m_ws || !m_ws->isValid()) return;

    outil* outil_actuel = toolManager.getActiveTool();
    Couche* couche_active = layer_manager.getActiveLayer();
    if (!outil_actuel || !couche_active) return;

    //Préparer le tableau de points (x,y)
    QJsonArray pointsArray;
    for (const QPoint& p : points) {
        QJsonObject pointObj;
        pointObj["x"] = p.x();
        pointObj["y"] = p.y();
        pointsArray.append(pointObj);
    }

    //couleur paquée en rgba
    QJsonObject colorObj;

    //pour la brush size et forme
    QJsonObject brushObj;
    brushObj["size"] = outil_actuel->getTailleCurseur();
    QString shapeStr = "round"; // Forme par défaut

    if (outilbrosse* b = dynamic_cast<outilbrosse*>(outil_actuel)) {

        brushObj["type"] = "brush";

        QColor c = b->getCouleur();
        colorObj["r"] = c.red();
        colorObj["g"] = c.green();
        colorObj["b"] = c.blue();
        colorObj["a"] = c.alphaF(); // opacité


        Qt::PenCapStyle cap = b->getShape();
        if (cap == Qt::SquareCap) shapeStr = "square";
        else if (cap == Qt::FlatCap) shapeStr = "flat";
    } else if (outilgomme* e = dynamic_cast<outilgomme*>(outil_actuel)) {

        brushObj["type"] = "eraser";

        colorObj["r"] = 0; colorObj["g"] = 0; colorObj["b"] = 0; colorObj["a"] = 1.0;


        EraserShape shape = e->getShape();
        if (shape == EraserShape::Square) shapeStr = "square";
        else if (shape == EraserShape::Line) shapeStr = "line";
        else shapeStr = "circle";
    }
    else {
        return ; //pas encore implémenté
    }



    brushObj["shape"] = shapeStr; //on pack tout

    //Le trait réunissant tout
    QJsonObject strokePayload;
    strokePayload["layerId"] = QString::number(couche_active->getId());
    strokePayload["points"] = pointsArray;
    strokePayload["color"] = colorObj;
    strokePayload["brush"] = brushObj;

    QJsonObject fullMessage;
    fullMessage["type"] = "req.pixel.brush.stroke";
    fullMessage["payload"] = strokePayload;

    QJsonDocument doc(fullMessage); //transformer en Json
    m_ws->sendTextMessage(QString::fromUtf8(doc.toJson(QJsonDocument::Compact)));
}

void MainWindow::receivePoints(const QVariantMap &rawPayload) {
    if (rawPayload.isEmpty()) return;

    // Cas 1 (live): payload = { ..., stroke: {...} }
    // Cas 2 (history): payload = {...stroke...}
    QVariantMap strokeData = rawPayload;
    if (strokeData.contains("stroke") && strokeData["stroke"].canConvert<QVariantMap>()) {
        strokeData = strokeData["stroke"].toMap();
    }

    if (strokeData.isEmpty()) return;

    int targetLayerId = strokeData["layerId"].toString().toInt();
    Couche* couche_cible = layer_manager.getLayer(targetLayerId);
    if (!couche_cible) return;

    QVariantMap colorMap = strokeData["color"].toMap();
    QColor brushColor(
        colorMap["r"].toInt(),
        colorMap["g"].toInt(),
        colorMap["b"].toInt()
    );
    double alpha = colorMap.value("a", 1.0).toDouble();
    alpha = qBound(0.0, alpha, 1.0);
    brushColor.setAlphaF(alpha);

    QVariantMap brushMap = strokeData["brush"].toMap();
    QString brushType = brushMap["type"].toString();
    int brushSize = qMax(1, static_cast<int>(brushMap.value("size", 1.0).toDouble()));
    QString shapeStr = brushMap.value("shape", QString("round")).toString();

    const QVariantList pointsList = strokeData["points"].toList();
    if (pointsList.isEmpty()) return;

    // Préparer le stylo (si brosse)
    QPen pen(brushColor);
    pen.setWidth(brushSize);
    pen.setJoinStyle(Qt::RoundJoin);

    if (shapeStr == "square") pen.setCapStyle(Qt::SquareCap);
    else if (shapeStr == "flat") pen.setCapStyle(Qt::FlatCap);
    else pen.setCapStyle(Qt::RoundCap);

    bool hasPrev = false;
    QPoint prev;

    for (const QVariant& ptVar : pointsList) {
        QVariantMap ptMap = ptVar.toMap();
        QPoint p(ptMap["x"].toInt(), ptMap["y"].toInt());

        QPoint p0 = hasPrev ? prev : p;

        if (brushType == "eraser") {
            couche_cible->supprimer(p0, p, static_cast<float>(brushSize));
        } else {
            couche_cible->dessiner(p0, p, pen);
        }

        prev = p;
        hasPrev = true;
    }

    update();
}

QPoint MainWindow::screenToWorld(const QPoint& p) {
    return (m_camera + p / m_zoom).toPoint();
}


void MainWindow::envoyerTraitEnCours() {
    // Pour le streaming, il faut au moins 2 points pour former un segment
    if (m_pointsTraitCourant.size() < 2) return;

    sendPoints(m_pointsTraitCourant);
    m_hasSentChunkDuringCurrentStroke = true;

    // On garde le dernier point pour raccorder le chunk suivant
    QPoint last = m_pointsTraitCourant.last();
    m_pointsTraitCourant.clear();
    m_pointsTraitCourant.append(last);
}

void MainWindow::applyZoomAt(const QPoint& screenPos, double zoomFactor) {
    QPointF worldBefore = m_camera + screenPos / m_zoom;
    m_zoom *= zoomFactor;

    // Borner le zoom entre 10% et 1000%
    if(m_zoom < 0.1) m_zoom = 0.1;
    if(m_zoom > 10.0) m_zoom = 10.0;

    m_camera = worldBefore - screenPos / m_zoom;
    update(); // Redessine avec le nouveau zoom
}

void MainWindow::wheelEvent(QWheelEvent *event) {
    QPoint mousePos = event->position().toPoint();

    if (!isInMapViewport(mousePos)) {
        event->ignore();
        return;
    }

    QPoint posSurViewport = event->position().toPoint() - QPoint(m_offsetX, m_offsetY);

    double steps = event->angleDelta().y() / 120.0;
    double factor = std::pow(1.15, steps);

    applyZoomAt(posSurViewport, factor);
    event->accept();
}

void MainWindow::centerOn(const QPointF& worldPos) {

    int offsetX = m_offsetX;
    int offsetY = m_offsetY;
    // On calcule la vue basée sur l'espace RESTANT de la fenêtre
    double viewW = (width() - offsetX) / m_zoom;
    double viewH = (height() - offsetY) / m_zoom;

    m_camera.setX(worldPos.x() - viewW / 2.0);
    m_camera.setY(worldPos.y() - viewH / 2.0);

    update();
}


void MainWindow::setWs(QWebSocket *ws) {
    if (m_ws == ws) return;

    if (m_ws) {
        m_ws->disconnect(this);
    }

    m_ws = ws;

    if (m_ws) {
        connect(m_ws, &QWebSocket::textMessageReceived, this, &MainWindow::onTextMessageReceived);
    }

    }

void MainWindow::onTextMessageReceived(const QString &message) {
    //transformer le texte reçu en un dictionnaire
    QJsonDocument doc = QJsonDocument::fromJson(message.toUtf8());
    if (!doc.isObject()) return;

    QVariantMap data = doc.toVariant().toMap();
    QString type = data["type"].toString();
    QVariantMap payload = data["payload"].toMap();

    if (type == "evt.pixel.stroke.applied") {
        // payload contient { projectId, serverSeq, fromConnId, userId, stroke }
        receivePoints(payload);
    }
    else if (type == "pixel.brush.stroke") {
    // historique renvoyé au join : payload est directement le stroke
    receivePoints(payload);
    }
}

void MainWindow::keyPressEvent(QKeyEvent *event)
{

    double moveAmount = 50.0 / m_zoom;  // Le déplacement s'adapte au zoom
    QPointF delta(0, 0);

    switch (event->key()) {
        case Qt::Key_Up:
            delta.setY(-moveAmount);
            break;
        case Qt::Key_Down:
            delta.setY(+moveAmount);
            break;
        case Qt::Key_Left:
            delta.setX(-moveAmount);
            break;
        case Qt::Key_Right:
            delta.setX(+moveAmount);
            break;
        case Qt::Key_Z:  // Haut (AZERTY: Z)
            delta.setY(-moveAmount);
            break;
        case Qt::Key_S:  // Bas (AZERTY: S)
            delta.setY(+moveAmount);
            break;
        case Qt::Key_Q:  // Gauche (AZERTY: Q)
            delta.setX(-moveAmount);
            break;
        case Qt::Key_D:  // Droite (AZERTY: D)
            delta.setX(+moveAmount);
            break;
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
        worldRect.width() * m_zoom,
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

