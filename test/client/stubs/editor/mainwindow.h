#ifndef TEST_STUB_EDITOR_MAINWINDOW_H
#define TEST_STUB_EDITOR_MAINWINDOW_H

#include <QMainWindow>
#include <QString>
#include <QJsonObject>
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

    void setProjectDisplayName(const QString& projectName) { m_projectName = projectName; }
    QString projectDisplayName() const { return m_projectName; }
    bool applyArchiveDocument(const QJsonObject&, QString* = nullptr) { return true; }

    int mapWidthPx() const { return m_mapWidthPx; }
    int mapHeightPx() const { return m_mapHeightPx; }
    int scaleMeters() const { return m_scaleMeters; }
    int scalePixels() const { return m_scalePixels; }
    int userId() const { return m_userId; }
    QString username() const { return m_username; }

private:
    int m_mapWidthPx;
    int m_mapHeightPx;
    int m_scaleMeters;
    int m_scalePixels;
    int m_userId = -1;
    QString m_username;
    QString m_projectName;
    QWebSocket* m_ws = nullptr;
};

#endif
