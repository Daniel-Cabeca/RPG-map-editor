#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QMouseEvent>
#include <QListWidget>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QWheelEvent>
#include <cmath>
#include <QTimer>
#include <QVBoxLayout>
#include <QWebSocket>
#include <QCursor>
#include <QEvent>
#include <QEnterEvent>


#include "editor/layers/layermanager.h"
#include "editor/tools/toolmanager.h"
#include "editor/assets/sprite_window.h"
#include "editor/layers/layerType.h"
#include "sprite_loader.h"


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

    double getZoom() const { return m_zoom; }
    QPointF getCamera() const { return m_camera; }

    int getMapWidth() const { return 1500; }
    int getMapHeight() const { return 1500; }

    void centerOn(const QPointF& worldPos);

    int getOffsetX() const { return m_offsetX; }
    int getOffsetY() const { return m_offsetY; }


    QWebSocket* getWs() const { return m_ws; }
    void setWs(QWebSocket* ws);

private:
    Ui::MainWindow *ui;
    ToolManager toolManager;
    LayerManager layer_manager;
    sprite_window *m_spriteSelector = nullptr;
    sprite_loader sprites;

    QRect calculateBoundingRect(const QVector<QPoint>& points);

    int m_requestCounter = 0;

    QWebSocket* m_ws = nullptr;

    double m_zoom = 1.0;
    QPointF m_camera{0, 0};

    QPoint screenToWorld(const QPoint& p);
    void applyZoomAt(const QPoint& screenPos, double zoomFactor);
    void enableMouseTrackingRecursively(QWidget* widget);

    int m_offsetX = 310;
    int m_offsetY = 60;


    QVector<QPoint> m_pointsTraitCourant;
    QTimer* m_timerReseau;
    bool m_hasSentChunkDuringCurrentStroke = false;

    QCursor m_mapCursor;

    bool isInMapViewport(const QPoint& pos) const;
    void refreshCursorForPosition(const QPoint& pos);

    QRect worldRectToScreenRect(const QRect& worldRect, int paddingPx = 0) const;
    QRect strokeDirtyRect(const QPoint& a, const QPoint& b, int brushSize) const;

    void toggle_sprite_window();

protected:
    // ===== Event ======
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void enterEvent(QEnterEvent *event) override;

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

    // ===== CALQUES SYNC =====
    void sendMsgLayer(const QString& action, int layerId, const QString& layerName = "", LayerType layerType = LayerType::unknown);    
    void receiveMsgLayer(const QVariantMap& layerData);


    // ===== Synchro =====
    void onTextMessageReceived(const QString &message);
    void envoyerTraitEnCours();

};

#endif // MAINWINDOW_H

