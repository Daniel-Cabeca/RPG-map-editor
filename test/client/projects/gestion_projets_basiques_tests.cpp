#include <gtest/gtest.h>

#include <QCoreApplication>
#include <memory>

#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest/QSignalSpy>
#include <QtWebSockets/QWebSocket>
#include <QtWebSockets/QWebSocketServer>

#include "gestion_projets_basiques.hpp"

namespace {


bool signalReceived(QSignalSpy& spy, int timeoutMs = 2000) {
    return spy.count() > 0 || spy.wait(timeoutMs);
}

QString jsonMessage(const QString& type, const QJsonObject& payload = {}) {
    const QJsonObject root{{"type", type}, {"payload", payload}, {"requestId", 1}};
    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact));
}

struct ConnectedSockets {
    QWebSocketServer server{"project-repository-test", QWebSocketServer::NonSecureMode};
    QWebSocket client;
    std::unique_ptr<QWebSocket> serverPeer;
    bool ready = false;

    ConnectedSockets() {
        const bool listening = server.listen(QHostAddress::LocalHost, 0);
        EXPECT_TRUE(listening);
        if (!listening) {
            return;
        }

        QSignalSpy connectedSpy(&client, &QWebSocket::connected);
        QSignalSpy newConnectionSpy(&server, &QWebSocketServer::newConnection);

        client.open(QUrl(QString("ws://127.0.0.1:%1").arg(server.serverPort())));

        const bool clientConnected = signalReceived(connectedSpy);
        const bool serverAccepted = signalReceived(newConnectionSpy);
        EXPECT_TRUE(clientConnected);
        EXPECT_TRUE(serverAccepted);

        if (!clientConnected || !serverAccepted) {
            return;
        }

        if (server.hasPendingConnections()) {
            serverPeer.reset(server.nextPendingConnection());
        }

        EXPECT_NE(serverPeer, nullptr);
        ready = (serverPeer != nullptr);
    }

    bool isReady() const {
        return ready;
    }

    ~ConnectedSockets() {
        client.close();
        if (serverPeer) {
            serverPeer->close();
        }
        server.close();
    }
};


} // namespace

TEST(ProjectRepositoryRequestTest, SendsCreateRequestWithFixedBaseZoneAndScale) {
    ConnectedSockets sockets;
    ASSERT_TRUE(sockets.isReady());

    ProjectRepository repository(&sockets.client, 7, nullptr);

    QSignalSpy messageSpy(sockets.serverPeer.get(), &QWebSocket::textMessageReceived);

    repository.sendRequest_create("Carte coop", 2048, 1024, 10, 5);

    ASSERT_TRUE(signalReceived(messageSpy));
    const QString rawMessage = messageSpy.takeFirst().at(0).toString();
    const QJsonObject root = QJsonDocument::fromJson(rawMessage.toUtf8()).object();
    const QJsonObject payload = root.value("payload").toObject();

    EXPECT_EQ(root.value("type").toString(), QString("req.project.create"));
    EXPECT_EQ(payload.value("name").toString(), QString("Carte coop"));
    EXPECT_EQ(payload.value("userId").toInt(), 7);
    EXPECT_EQ(payload.value("mapWidthPx").toInt(), 2048);
    EXPECT_EQ(payload.value("mapHeightPx").toInt(), 1024);
    EXPECT_EQ(payload.value("scaleMeters").toInt(), 10);
    EXPECT_EQ(payload.value("scalePixels").toInt(), 5);
    EXPECT_DOUBLE_EQ(payload.value("metersPerPixel").toDouble(), 2.0);
}

TEST(ProjectRepositoryRequestTest, RejectsInvalidBaseZoneOrScaleBeforeSending) {
    ConnectedSockets sockets;
    ASSERT_TRUE(sockets.isReady());

    ProjectRepository repository(&sockets.client, 7, nullptr);

    QSignalSpy errorSpy(&repository, &ProjectRepository::networkError);
    QSignalSpy messageSpy(sockets.serverPeer.get(), &QWebSocket::textMessageReceived);

    repository.sendRequest_create("Carte invalide", 0, 1024, 10, 5);

    ASSERT_EQ(errorSpy.count(), 1);
    EXPECT_EQ(errorSpy.takeFirst().at(0).toString(),
              QString("Impossible de créer le projet : dimensions ou échelle invalides."));
    EXPECT_FALSE(signalReceived(messageSpy, 250));
}

TEST(ProjectRepositoryRequestTest, SendsJoinCodeRequestForExistingProject) {
    ConnectedSockets sockets;
    ASSERT_TRUE(sockets.isReady());

    ProjectRepository repository(&sockets.client, 11, nullptr);

    QSignalSpy messageSpy(sockets.serverPeer.get(), &QWebSocket::textMessageReceived);

    repository.sendRequest_joinMembers(11, "CODE42");

    ASSERT_TRUE(signalReceived(messageSpy));
    const QString rawMessage = messageSpy.takeFirst().at(0).toString();
    const QJsonObject root = QJsonDocument::fromJson(rawMessage.toUtf8()).object();
    const QJsonObject payload = root.value("payload").toObject();

    EXPECT_EQ(root.value("type").toString(), QString("req.member.join"));
    EXPECT_EQ(payload.value("userId").toInt(), 11);
    EXPECT_EQ(payload.value("code").toString(), QString("CODE42"));
}

TEST(ProjectRepositoryRequestTest, SendsShareRequestWithSelectedRole) {
    ConnectedSockets sockets;
    ASSERT_TRUE(sockets.isReady());

    ProjectRepository repository(&sockets.client, 11, nullptr);

    QSignalSpy messageSpy(sockets.serverPeer.get(), &QWebSocket::textMessageReceived);

    repository.sendRequest_shareCode(11, 33, ProjectRole::Viewer);

    ASSERT_TRUE(signalReceived(messageSpy));
    const QString rawMessage = messageSpy.takeFirst().at(0).toString();
    const QJsonObject root = QJsonDocument::fromJson(rawMessage.toUtf8()).object();
    const QJsonObject payload = root.value("payload").toObject();

    EXPECT_EQ(root.value("type").toString(), QString("req.project.share"));
    EXPECT_EQ(payload.value("userId").toInt(), 11);
    EXPECT_EQ(payload.value("projectId").toInt(), 33);
    EXPECT_EQ(payload.value("role").toString(), QString("viewer"));
}

TEST(ProjectRepositoryRequestTest, SendsExportSnapshotRequestWithoutJoiningProject) {
    ConnectedSockets sockets;
    ASSERT_TRUE(sockets.isReady());

    ProjectRepository repository(&sockets.client, 11, nullptr);

    QSignalSpy messageSpy(sockets.serverPeer.get(), &QWebSocket::textMessageReceived);

    repository.sendRequest_exportSnapshot(33);

    ASSERT_TRUE(signalReceived(messageSpy));
    const QString rawMessage = messageSpy.takeFirst().at(0).toString();
    const QJsonObject root = QJsonDocument::fromJson(rawMessage.toUtf8()).object();
    const QJsonObject payload = root.value("payload").toObject();

    EXPECT_EQ(root.value("type").toString(), QString("req.project.export_snapshot"));
    EXPECT_EQ(payload.value("projectId").toInt(), 33);
}

TEST(ProjectRepositoryResponseTest, ParsesProjectListWithRolesAndScaleInformation) {
    ProjectRepository repository(nullptr, 7, nullptr);

    bool received = false;
    std::vector<ProjectMetaData> captured;
    QObject::connect(&repository, &ProjectRepository::projectListReceived,
                     [&](const std::vector<ProjectMetaData>& list) {
                         received = true;
                         captured = list;
                     });

    QJsonArray projectList;
    projectList.append(QJsonObject{{"id", 1},
                                   {"name", "Alpha"},
                                   {"role", "owner"},
                                   {"mapWidthPx", 1200},
                                   {"mapHeightPx", 800},
                                   {"scaleMeters", 4},
                                   {"scalePixels", 2},
                                   {"metersPerPixel", 2.0}});
    projectList.append(QJsonObject{{"id", 2},
                                   {"name", "Beta"},
                                   {"role", "editor"},
                                   {"mapWidthPx", 900},
                                   {"mapHeightPx", 700},
                                   {"scaleMeters", 5},
                                   {"scalePixels", 2}});

    repository.onTextMessageReceived(jsonMessage("res.project.list_ok", {{"projectList", projectList}}));

    ASSERT_TRUE(received);
    ASSERT_EQ(captured.size(), 2u);

    EXPECT_EQ(captured[0].id, 1);
    EXPECT_EQ(QString::fromStdString(captured[0].name), QString("Alpha"));
    EXPECT_EQ(captured[0].role, ProjectRole::Owner);
    EXPECT_EQ(captured[0].mapWidthPx, 1200);
    EXPECT_EQ(captured[0].mapHeightPx, 800);
    EXPECT_DOUBLE_EQ(captured[0].metersPerPixel, 2.0);

    EXPECT_EQ(captured[1].id, 2);
    EXPECT_EQ(QString::fromStdString(captured[1].name), QString("Beta"));
    EXPECT_EQ(captured[1].role, ProjectRole::Editor);
    EXPECT_EQ(captured[1].scaleMeters, 5);
    EXPECT_EQ(captured[1].scalePixels, 2);
    EXPECT_DOUBLE_EQ(captured[1].metersPerPixel, 2.5);
}

TEST(ProjectRepositoryResponseTest, EmitsProjectOpenedWhenJoinSucceeds) {
    ProjectRepository repository(nullptr, 7, nullptr);

    bool opened = false;
    ProjectId openedId = -1;
    int width = 0;
    int height = 0;
    int scaleMeters = 0;
    int scalePixels = 0;

    QObject::connect(&repository, &ProjectRepository::projectOpened,
                     [&](ProjectId id, ProjectRole /*role*/, int mapWidthPx, int mapHeightPx, int meters, int pixels, const QJsonArray& /*history*/) {
                         opened = true;
                         openedId = id;
                         width = mapWidthPx;
                         height = mapHeightPx;
                         scaleMeters = meters;
                         scalePixels = pixels;
                     });

    repository.onTextMessageReceived(jsonMessage("res.project.joined",
                                                 {{"projectId", 42},
                                                  {"mapWidthPx", 1600},
                                                  {"mapHeightPx", 900},
                                                  {"scaleMeters", 12},
                                                  {"scalePixels", 3}}));

    ASSERT_TRUE(opened);
    EXPECT_EQ(openedId, 42);
    EXPECT_EQ(width, 1600);
    EXPECT_EQ(height, 900);
    EXPECT_EQ(scaleMeters, 12);
    EXPECT_EQ(scalePixels, 3);
}

TEST(ProjectRepositoryResponseTest, EmitsProjectExportSnapshotWhenSnapshotSucceeds) {
    ProjectRepository repository(nullptr, 7, nullptr);

    bool received = false;
    ProjectId snapshotId = -1;
    QString snapshotName;
    ProjectRole snapshotRole = ProjectRole::Viewer;
    int width = 0;
    int height = 0;
    int scaleMeters = 0;
    int scalePixels = 0;
    QJsonArray snapshotHistory;

    QObject::connect(&repository, &ProjectRepository::projectExportSnapshotReceived,
                     [&](ProjectId id, const QString& name, ProjectRole role, int mapWidthPx, int mapHeightPx,
                         int meters, int pixels, const QJsonArray& history) {
                         received = true;
                         snapshotId = id;
                         snapshotName = name;
                         snapshotRole = role;
                         width = mapWidthPx;
                         height = mapHeightPx;
                         scaleMeters = meters;
                         scalePixels = pixels;
                         snapshotHistory = history;
                     });

    QJsonArray history;
    history.append(QJsonObject{{"type", "layer.create"}});

    repository.onTextMessageReceived(jsonMessage("res.project.export_snapshot",
                                                 {{"projectId", 42},
                                                  {"name", "Donjon"},
                                                  {"role", "editor"},
                                                  {"mapWidthPx", 1600},
                                                  {"mapHeightPx", 900},
                                                  {"scaleMeters", 12},
                                                  {"scalePixels", 3},
                                                  {"history", history}}));

    ASSERT_TRUE(received);
    EXPECT_EQ(snapshotId, 42);
    EXPECT_EQ(snapshotName, QString("Donjon"));
    EXPECT_EQ(snapshotRole, ProjectRole::Editor);
    EXPECT_EQ(width, 1600);
    EXPECT_EQ(height, 900);
    EXPECT_EQ(scaleMeters, 12);
    EXPECT_EQ(scalePixels, 3);
    ASSERT_EQ(snapshotHistory.size(), 1);
}

TEST(ProjectRepositoryResponseTest, EmitsMembersListForPermissionManagement) {
    ProjectRepository repository(nullptr, 7, nullptr);

    bool received = false;
    std::vector<ProjectMember> captured;
    QObject::connect(&repository, &ProjectRepository::membersListReceived,
                     [&](const std::vector<ProjectMember>& members) {
                         received = true;
                         captured = members;
                     });

    QJsonArray members;
    members.append(QJsonObject{{"userId", 7}, {"username", "alice"}, {"role", "owner"}});
    members.append(QJsonObject{{"userId", 9}, {"username", "bob"}, {"role", "viewer"}});

    repository.onTextMessageReceived(jsonMessage("res.project.members.list_ok", {{"membersList", members}}));

    ASSERT_TRUE(received);
    ASSERT_EQ(captured.size(), 2u);
    EXPECT_EQ(captured[0].userId, 7);
    EXPECT_EQ(captured[0].username, QString("alice"));
    EXPECT_EQ(captured[0].role, ProjectRole::Owner);
    EXPECT_EQ(captured[1].userId, 9);
    EXPECT_EQ(captured[1].role, ProjectRole::Viewer);
}

TEST(ProjectRepositoryResponseTest, EmitsShareCodeGeneratedSignal) {
    ProjectRepository repository(nullptr, 7, nullptr);

    QString code;
    QObject::connect(&repository, &ProjectRepository::shareCodeGenerated,
                     [&](const QString& generatedCode) { code = generatedCode; });

    repository.onTextMessageReceived(jsonMessage("res.project.shared", {{"code", "ONETIME"}}));

    EXPECT_EQ(code, QString("ONETIME"));
}

TEST(ProjectRepositoryResponseTest, RefreshesProjectListWhenMembershipChanges) {
    ConnectedSockets sockets;
    ASSERT_TRUE(sockets.isReady());

    ProjectRepository repository(&sockets.client, 7, nullptr);

    QSignalSpy messageSpy(sockets.serverPeer.get(), &QWebSocket::textMessageReceived);

    repository.onTextMessageReceived(jsonMessage("member.joined"));

    ASSERT_TRUE(signalReceived(messageSpy));
    const QString rawMessage = messageSpy.takeFirst().at(0).toString();
    const QJsonObject root = QJsonDocument::fromJson(rawMessage.toUtf8()).object();

    EXPECT_EQ(root.value("type").toString(), QString("req.project.list"));
    EXPECT_TRUE(root.value("payload").toObject().isEmpty());
}

TEST(ProjectRepositoryResponseTest, ReportsInvalidJsonFromServer) {
    ProjectRepository repository(nullptr, 7, nullptr);

    QSignalSpy errorSpy(&repository, &ProjectRepository::networkError);

    repository.onTextMessageReceived("not-a-json-message");

    ASSERT_EQ(errorSpy.count(), 1);
    EXPECT_TRUE(errorSpy.takeFirst().at(0).toString().startsWith("Message reçu invalide (JSON) : "));
}

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
