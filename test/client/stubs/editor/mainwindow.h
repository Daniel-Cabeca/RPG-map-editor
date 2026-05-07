#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QWebSocket>

#include "projects/project_member.hpp"

class MainWindow : public QMainWindow
{
public:
    explicit MainWindow(int mapWidthPx = 1500,
                        int mapHeightPx = 1500,
                        int scaleMeters = 1,
                        int scalePixels = 1,
                        QWidget *parent = nullptr)
        : QMainWindow(parent)
        , m_mapWidthPx(mapWidthPx)
        , m_mapHeightPx(mapHeightPx)
        , m_scaleMeters(scaleMeters)
        , m_scalePixels(scalePixels)
    {
    }

    MainWindow(int myUserId,
               ProjectRole /*role*/,
               int mapWidthPx,
               int mapHeightPx,
               int scaleMeters,
               int scalePixels,
               QWidget *parent = nullptr)
        : MainWindow(mapWidthPx, mapHeightPx, scaleMeters, scalePixels, parent)
    {
        m_userId = myUserId;
    }

    ~MainWindow() override = default;

    void setWs(QWebSocket* ws)
    {
        m_ws = ws;
    }

    QWebSocket* ws() const
    {
        return m_ws;
    }

    void setMyUserId(int userId, const QString& username)
    {
        m_userId = userId;
        m_username = username;
    }

    int userId() const
    {
        return m_userId;
    }

    QString username() const
    {
        return m_username;
    }

    void setProjectDisplayName(const QString& projectName)
    {
        m_projectDisplayName = projectName;
    }

    QString projectDisplayName() const
    {
        return m_projectDisplayName;
    }

    int mapWidthPx() const
    {
        return m_mapWidthPx;
    }

    int mapHeightPx() const
    {
        return m_mapHeightPx;
    }

    int scaleMeters() const
    {
        return m_scaleMeters;
    }

    int scalePixels() const
    {
        return m_scalePixels;
    }

    void loadProjectHistory(const QJsonArray& history)
    {
        m_history = history;
    }

    QJsonArray loadedHistory() const
    {
        return m_history;
    }

    bool applyArchiveDocument(const QJsonObject& archive, QString* errorMessage = nullptr)
    {
        Q_UNUSED(archive);
        if (errorMessage) {
            errorMessage->clear();
        }
        return true;
    }

    bool exportArchiveToFile(const QString& filePath, QString* errorMessage = nullptr) const {
        Q_UNUSED(filePath);
        if (errorMessage) {
            errorMessage->clear();
        }
        return true;
    }

    bool exportVisibleBaseImageToFile(const QString& filePath, QString* errorMessage = nullptr) const
    {
        Q_UNUSED(filePath);
        if (errorMessage) {
            errorMessage->clear();
        }
        return true;
    }


    void onLiveRoleChanged(ProjectId, UserId, ProjectRole){}

private:
    int m_mapWidthPx = 1500;
    int m_mapHeightPx = 1500;
    int m_scaleMeters = 1;
    int m_scalePixels = 1;

    int m_userId = -1;
    QString m_username;
    QString m_projectDisplayName;

    QWebSocket* m_ws = nullptr;
    QJsonArray m_history;
};

#endif // MAINWINDOW_H