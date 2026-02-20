#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QMouseEvent>
#include <QListWidget>
#include <QWebSocket>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QWheelEvent>
#include <cmath>
#include "layermanager.h"
#include "WsClient.h"


#include "layermanager.h"
#include "toolmanager.h"
#include <QVBoxLayout>

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

    void update_curseur();
    void updateLayerDisplay();

    void sendPoints(const QVector<QPoint>& points);
    void receivePoints(const QVariantMap& payload);

    QWebSocket *webSocket() const;
    void setWebSocket(QWebSocket *newWebSocket);

    double getZoom() const { return m_zoom; }
    QPointF getCamera() const { return m_camera; }
    int getMapWidth() const { return 1500; }
    int getMapHeight() const { return 1500; }

    void centerOn(const QPointF& worldPos);

    int getOffsetX() const { return m_offsetX; }
    int getOffsetY() const { return m_offsetY; }

private:
    Ui::MainWindow *ui;
    ToolManager toolManager;
    LayerManager layer_manager;

    QRect calculateBoundingRect(const QVector<QPoint>& points);

    int m_requestCounter = 0;
    WsClient *m_wsClient;

    double m_zoom = 1.0;
    QPointF m_camera{0, 0};
    QPoint screenToWorld(const QPoint& p);
    void applyZoomAt(const QPoint& screenPos, double zoomFactor);

    int m_offsetX = 310;
    int m_offsetY = 60;

protected:
    // ===== Event ======
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private slots:
    // ===== OUTILS =====
    void choix_brosse();
    void choix_gomme();
    void changer_taille(int valeur);
    void changer_couleur();

    // ===== CALQUES =====
    void onAddLayer();
    void onRemoveLayer();
    void onLayerClicked(QListWidgetItem* item);
    void onLayerVisibilityChanged(QListWidgetItem* item);
};

#endif // MAINWINDOW_H