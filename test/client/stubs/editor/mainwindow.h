#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QWebSocket>

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(int mapWidthPx = 1500,
                        int mapHeightPx = 1500,
                        int scaleMeters = 1,
                        int scalePixels = 1,
                        QWidget *parent = nullptr)
        : QMainWindow(parent)
    {
        Q_UNUSED(mapWidthPx);
        Q_UNUSED(mapHeightPx);
        Q_UNUSED(scaleMeters);
        Q_UNUSED(scalePixels);
    }

    ~MainWindow() override = default;

    void setWs(QWebSocket* ws)
    {
        Q_UNUSED(ws);
    }

    void setMyUserId(int userId, const QString& username)
    {
        Q_UNUSED(userId);
        Q_UNUSED(username);
    }

    void setProjectDisplayName(const QString& projectName)
    {
        m_projectDisplayName = projectName;
    }

    QString projectDisplayName() const
    {
        return m_projectDisplayName;
    }

    void loadProjectHistory(const QJsonArray& history)
    {
        Q_UNUSED(history);
    }

    bool applyArchiveDocument(const QJsonObject& archive, QString* errorMessage = nullptr)
    {
        Q_UNUSED(archive);
        if (errorMessage) {
            errorMessage->clear();
        }
        return true;
    }

private:
    QString m_projectDisplayName;
};

#endif // MAINWINDOW_H