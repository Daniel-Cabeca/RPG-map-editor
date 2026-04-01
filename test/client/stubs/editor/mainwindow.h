#ifndef TEST_STUB_EDITOR_MAINWINDOW_H
#define TEST_STUB_EDITOR_MAINWINDOW_H

#include <QMainWindow>
#include <QPointF>
#include <QString>
#include <QWebSocket>

class MainWindow : public QMainWindow {
public:
    explicit MainWindow(int mapWidthPx = 1500,
                        int mapHeightPx = 1500,
                        int scaleMeters = 1,
                        int scalePixels = 1,
                        QWidget* parent = nullptr)
        : QMainWindow(parent)
        , m_mapWidthPx(mapWidthPx)
        , m_mapHeightPx(mapHeightPx)
        , m_scaleMeters(scaleMeters)
        , m_scalePixels(scalePixels) {}

    void setWs(QWebSocket* ws) { m_ws = ws; }
    QWebSocket* ws() const { return m_ws; }

    void setMyUserId(int userId, const QString& username) {
        m_userId = userId;
        m_username = username;
    }

    int mapWidthPx() const { return m_mapWidthPx; }
    int mapHeightPx() const { return m_mapHeightPx; }
    int scaleMeters() const { return m_scaleMeters; }
    int scalePixels() const { return m_scalePixels; }
    int userId() const { return m_userId; }
    QString username() const { return m_username; }

    int getMapWidth() const { return m_mapWidthPx; }
    int getMapHeight() const { return m_mapHeightPx; }
    double getZoom() const { return m_zoom; }
    QPointF getCamera() const { return m_camera; }
    int getOffsetX() const { return m_offsetX; }
    int getOffsetY() const { return m_offsetY; }

    void setZoom(double zoom) { m_zoom = zoom; }
    void setCamera(const QPointF& camera) { m_camera = camera; }
    void setViewportOffsets(int offsetX, int offsetY) {
        m_offsetX = offsetX;
        m_offsetY = offsetY;
    }

    void centerOn(const QPointF& worldPos) {
        m_lastCenteredOn = worldPos;
        ++m_centerOnCallCount;
    }

    QPointF lastCenteredOn() const { return m_lastCenteredOn; }
    int centerOnCallCount() const { return m_centerOnCallCount; }

private:
    int m_mapWidthPx;
    int m_mapHeightPx;
    int m_scaleMeters;
    int m_scalePixels;
    int m_userId = -1;
    QString m_username;
    QWebSocket* m_ws = nullptr;
    double m_zoom = 1.0;
    QPointF m_camera{0.0, 0.0};
    int m_offsetX = 0;
    int m_offsetY = 0;
    QPointF m_lastCenteredOn{0.0, 0.0};
    int m_centerOnCallCount = 0;
};

#endif
