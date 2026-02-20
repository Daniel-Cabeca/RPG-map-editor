#include "mainwindow.h"
#include "./ui_mainwindow.h"
#include "outilbrosse.h"
#include "outilgomme.h"
#include "minimap.h"

#include <QColorDialog>
#include <QVector>
#include <QKeyEvent>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);


    this->setWindowTitle("RPG Layer Editor - Paint App");
    this->setMouseTracking(true);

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

    m_wsClient = new WsClient(this);
    connect(m_wsClient, &WsClient::strokeReceived, this, &MainWindow::receivePoints);

    updateLayerDisplay();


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

    this->setCursor(QCursor(pixmap, (d + 4) / 2, (d + 4) / 2));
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

            // 1. On vérifie que la souris clique bien dans la zone à droite des menus
            if (event->pos().x() >= offsetX && event->pos().y() >= offsetY) {

                QPoint posSurViewport = event->pos() - QPoint(offsetX, offsetY);
                QPoint worldPos = screenToWorld(posSurViewport);

                // 2. On vérifie que le curseur est bien AU DESSUS de la feuille blanche
                if (worldPos.x() >= 0 && worldPos.x() < 1500 &&
                    worldPos.y() >= 0 && worldPos.y() < 1500) {

                    currentTool->setDernierePosition(worldPos);
                    currentTool->appliquer(worldPos, *couche_active);
                    update();
                }
            }
        }
    }
}

void MainWindow::mouseMoveEvent(QMouseEvent *event) {
    if (event->buttons() & Qt::LeftButton) {
        outil* currentTool = toolManager.getActiveTool();
        Couche* activeLayer = layer_manager.getActiveLayer();

        if (currentTool && activeLayer) {
            int offsetX = m_offsetX;
            int offsetY = m_offsetY;

            // Mêmes vérifications pour le mouvement
            if (event->pos().x() >= offsetX && event->pos().y() >= offsetY) {

                QPoint posSurViewport = event->pos() - QPoint(offsetX, offsetY);
                QPoint worldPos = screenToWorld(posSurViewport);

                if (worldPos.x() >= 0 && worldPos.x() < 1500 &&
                    worldPos.y() >= 0 && worldPos.y() < 1500) {

                    currentTool->appliquer(worldPos, *activeLayer);
                    update();
                }
            }
        }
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
    painter.fillRect(viewport, QColor("#1c1e21"));

    painter.setClipRect(viewport);

    painter.save();
    painter.translate(offsetX, offsetY);
    painter.scale(m_zoom, m_zoom);
    painter.translate(-m_camera);

    QRectF documentRect(0, 0, 1500, 1500);

    // Génération ultra-rapide d'un motif de damier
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
    painter.fillRect(documentRect, QBrush(checker));

    // 4. On dessine tes calques
    for (Couche* couche : layer_manager.getLayers()) {
        if (couche && couche->isVisible()) {
            painter.drawImage(0, 0, couche->getImage());
        }
    }

    painter.setPen(QPen(Qt::red, 2.0 / m_zoom));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(documentRect);

    painter.restore();
}
void MainWindow::choix_brosse() {
    toolManager.setActiveTool(toolManager.getTools()[0]);  // Index 0 = Brosse
    update_curseur();
}

void MainWindow::choix_gomme() {
    toolManager.setActiveTool(toolManager.getTools()[1]);  // Index 1 = Gomme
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
    if (!m_wsClient || !m_wsClient->connected()) return;

    outil* outil_actuel = toolManager.getActiveTool();
    Couche* couche_active = layer_manager.getActiveLayer();
    if (!outil_actuel || !couche_active) return;

    QJsonArray pointsArray;
    QString currentTime = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
    for (const QPoint& p : points) {
        QJsonObject pointObj;
        pointObj["x"] = static_cast<double>(p.x());
        pointObj["y"] = static_cast<double>(p.y());
        pointObj["pressure"] = 1.0; // Valeur par défaut
        pointObj["time"] = currentTime;
        pointsArray.append(pointObj);
    }

    // 2. Configuration de la couleur [cite: 283]
    QJsonObject colorObj;
    if (outilbrosse* b = dynamic_cast<outilbrosse*>(outil_actuel)) {
        QColor c = b->getCouleur();
        colorObj["r"] = c.red();
        colorObj["g"] = c.green();
        colorObj["b"] = c.blue();
        colorObj["a"] = c.alphaF();
    } else {
        colorObj["r"] = 0; colorObj["g"] = 0; colorObj["b"] = 0; colorObj["a"] = 0.0;
    }

    QJsonObject brushObj;
    brushObj["shape"] = "round";
    brushObj["size_m"] = static_cast<double>(outil_actuel->getTailleCurseur());

    QVariantMap strokeData;
    strokeData["points"] = pointsArray.toVariantList();
    strokeData["color"] = colorObj.toVariantMap();
    strokeData["brush"] = brushObj.toVariantMap();

    m_wsClient->sendStroke("projectA", QString::number(couche_active->getId()), strokeData);
}

void MainWindow::receivePoints(const QVariantMap &payload) {
    if (payload.isEmpty()) return;

    QString layerIdStr = payload["layerId"].toString();
    int targetLayerId = layerIdStr.toInt();

    QVariantMap bbox = payload["bbox"].toMap();
    int x = bbox["x"].toInt();
    int y = bbox["y"].toInt();

    QString base64Data = payload["delta"].toString();
    QByteArray binaryData = QByteArray::fromBase64(base64Data.toUtf8());

    QImage patch;
    if (!patch.loadFromData(binaryData, "PNG")) {
        return; // Échec du décodage
    }

    for (Couche* c : layer_manager.getLayers()) {
        if (c->getId() == targetLayerId) {
            QPainter painter(&c->getImage());
            painter.drawImage(x, y, patch);
            painter.end();
            break;
        }
    }
    update();
}
QPoint MainWindow::screenToWorld(const QPoint& p) {
    return (m_camera + p / m_zoom).toPoint();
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
    int offsetX = m_offsetX;
    int offsetY = m_offsetY;

    // Si la souris est sur les menus, on ignore le zoom de la carte
    if (event->position().x() < offsetX || event->position().y() < offsetY) return;

    QPoint posSurViewport = event->position().toPoint() - QPoint(offsetX, offsetY);

    double steps = event->angleDelta().y() / 120.0;
    double factor = std::pow(1.15, steps);

    applyZoomAt(posSurViewport, factor);
}
void MainWindow::centerOn(const QPointF& worldPos) {

    int offsetX = m_offsetX;
    int offsetY = m_offsetY;
    // On calcule la vue basée sur l'espace RESTANT de la fenêtre
    double viewW = (width() - offsetX) / m_zoom;
    double viewH = (height() - offsetY) / m_zoom;

    m_camera.setX(worldPos.x() - viewW / 2.0);
    m_camera.setY(worldPos.y() - viewH / 2.0);

    // J'ai retiré les "if (m_camera.x() < 0)" exprès !
    // La caméra a le droit d'être négative pour centrer une petite feuille sur un grand écran.

    update();
}

void MainWindow::keyPressEvent(QKeyEvent *event)
{
    if (event->isAutoRepeat()) {
        // Évite les répétitions si tu veux un contrôle discret
        // Ou laisse-le pour un déplacement fluide
    }

    double moveAmount = 50.0 / m_zoom;  // Le déplacement s'adapte au zoom
    QPointF delta(0, 0);

    switch (event->key()) {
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