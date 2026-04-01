#include <gtest/gtest.h>

#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QElapsedTimer>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QTimer>
#include <QtTest/QSignalSpy>
#include <QtWebSockets/QWebSocket>
#include <QtWebSockets/QWebSocketServer>

#define private public
#include "project_window.h"
#undef private

#include "editor/mainwindow.h"
#include "role_dialog.hpp"

namespace {

bool signalReceived(QSignalSpy& spy, int timeoutMs = 2000) {
    return spy.count() > 0 || spy.wait(timeoutMs);
}

QString jsonMessage(const QString& type, const QJsonObject& payload = {}) {
    const QJsonObject root{{"type", type}, {"payload", payload}, {"requestId", 1}};
    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact));
}

struct ConnectedSockets {
    QWebSocketServer server{"project-window-test", QWebSocketServer::NonSecureMode};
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

QDialog* waitForActiveDialog(int timeoutMs = 2000) {
    QElapsedTimer timer;
    timer.start();

    while (timer.elapsed() < timeoutMs) {
        qApp->processEvents();
        if (auto* dialog = qobject_cast<QDialog*>(qApp->activeModalWidget())) {
            return dialog;
        }
    }

    return nullptr;
}

QPushButton* buttonByText(QWidget* root, const QString& text) {
    const auto buttons = root->findChildren<QPushButton*>();
    for (auto* button : buttons) {
        if (button->text() == text) {
            return button;
        }
    }
    return nullptr;
}

QPushButton* requiredButton(GestionProjets& window, const char* objectName) {
    auto* button = window.findChild<QPushButton*>(QString::fromUtf8(objectName));
    EXPECT_NE(button, nullptr);
    return button;
}

QListWidget* requiredProjectsList(GestionProjets& window) {
    auto* list = window.findChild<QListWidget*>("listProjects");
    EXPECT_NE(list, nullptr);
    return list;
}

QRadioButton* radioByText(QWidget* root, const QString& text) {
    const auto radios = root->findChildren<QRadioButton*>();
    for (auto* radio : radios) {
        if (radio->text() == text) {
            return radio;
        }
    }
    return nullptr;
}

void dismissOpenMessageBoxes() {
    for (QWidget* widget : qApp->topLevelWidgets()) {
        if (auto* box = qobject_cast<QMessageBox*>(widget)) {
            box->accept();
        }
    }
}

ProjectMetaData makeProject(ProjectId id, const std::string& name, ProjectRole role) {
    ProjectMetaData project;
    project.id = id;
    project.name = name;
    project.role = role;
    return project;
}

void selectFirstProject(GestionProjets& window, ProjectRole role) {
    window.displayProjects({makeProject(42, "Alpha", role)});
    auto* list = requiredProjectsList(window);
    ASSERT_NE(list, nullptr);
    ASSERT_EQ(list->count(), 1);
    list->setCurrentRow(0);
    qApp->processEvents();
}

QJsonObject takeLastMessage(QSignalSpy& spy) {
    EXPECT_FALSE(spy.isEmpty());
    return QJsonDocument::fromJson(spy.takeLast().at(0).toString().toUtf8()).object();
}

} // namespace

TEST(ProjectWindowInitializationTest, RequestsProjectListAndStartsWithProjectActionsDisabled) {
    ConnectedSockets sockets;
    ASSERT_TRUE(sockets.isReady());

    QSignalSpy messageSpy(sockets.serverPeer.get(), &QWebSocket::textMessageReceived);

    GestionProjets window(&sockets.client, 7, "alice");

    ASSERT_TRUE(signalReceived(messageSpy));
    const QJsonObject root = takeLastMessage(messageSpy);

    EXPECT_EQ(root.value("type").toString(), QString("req.project.list"));
    EXPECT_TRUE(root.value("payload").toObject().isEmpty());

    auto* renameButton = requiredButton(window, "btn_renameProject");
    auto* deleteButton = requiredButton(window, "btn_pdelete");
    auto* shareButton = requiredButton(window, "btn_share");
    auto* manageMembersButton = requiredButton(window, "btn_manageMembers");

    ASSERT_NE(renameButton, nullptr);
    ASSERT_NE(deleteButton, nullptr);
    ASSERT_NE(shareButton, nullptr);
    ASSERT_NE(manageMembersButton, nullptr);

    EXPECT_FALSE(renameButton->isEnabled());
    EXPECT_FALSE(deleteButton->isEnabled());
    EXPECT_FALSE(shareButton->isEnabled());
    EXPECT_FALSE(manageMembersButton->isEnabled());
    EXPECT_TRUE(shareButton->isHidden());
    EXPECT_TRUE(manageMembersButton->isHidden());
}

TEST(ProjectWindowRoleTest, ViewerSelectionGraysOutRestrictedActions) {
    ConnectedSockets sockets;
    ASSERT_TRUE(sockets.isReady());

    GestionProjets window(&sockets.client, 7, "alice");
    selectFirstProject(window, ProjectRole::Viewer);

    auto* renameButton = requiredButton(window, "btn_renameProject");
    auto* deleteButton = requiredButton(window, "btn_pdelete");
    auto* shareButton = requiredButton(window, "btn_share");
    auto* manageMembersButton = requiredButton(window, "btn_manageMembers");

    ASSERT_NE(renameButton, nullptr);
    ASSERT_NE(deleteButton, nullptr);
    ASSERT_NE(shareButton, nullptr);
    ASSERT_NE(manageMembersButton, nullptr);

    EXPECT_EQ(window.selectedProjectId(), 42);
    EXPECT_EQ(window.selectedProjectRole(), ProjectRole::Viewer);
    EXPECT_FALSE(renameButton->isEnabled());
    EXPECT_FALSE(deleteButton->isEnabled());
    EXPECT_TRUE(shareButton->isEnabled());
    EXPECT_FALSE(manageMembersButton->isEnabled());
}

TEST(ProjectWindowRoleTest, EditorSelectionAllowsRenameAndShareButNotDeleteOrPermissionManagement) {
    ConnectedSockets sockets;
    ASSERT_TRUE(sockets.isReady());

    GestionProjets window(&sockets.client, 7, "alice");
    selectFirstProject(window, ProjectRole::Editor);

    auto* renameButton = requiredButton(window, "btn_renameProject");
    auto* deleteButton = requiredButton(window, "btn_pdelete");
    auto* shareButton = requiredButton(window, "btn_share");
    auto* manageMembersButton = requiredButton(window, "btn_manageMembers");

    ASSERT_NE(renameButton, nullptr);
    ASSERT_NE(deleteButton, nullptr);
    ASSERT_NE(shareButton, nullptr);
    ASSERT_NE(manageMembersButton, nullptr);

    EXPECT_EQ(window.selectedProjectRole(), ProjectRole::Editor);
    EXPECT_TRUE(renameButton->isEnabled());
    EXPECT_FALSE(deleteButton->isEnabled());
    EXPECT_TRUE(shareButton->isEnabled());
    EXPECT_FALSE(manageMembersButton->isEnabled());
}

TEST(ProjectWindowRoleTest, OwnerSelectionEnablesProjectManagementActions) {
    ConnectedSockets sockets;
    ASSERT_TRUE(sockets.isReady());

    GestionProjets window(&sockets.client, 7, "alice");
    selectFirstProject(window, ProjectRole::Owner);

    auto* renameButton = requiredButton(window, "btn_renameProject");
    auto* deleteButton = requiredButton(window, "btn_pdelete");
    auto* shareButton = requiredButton(window, "btn_share");
    auto* manageMembersButton = requiredButton(window, "btn_manageMembers");

    ASSERT_NE(renameButton, nullptr);
    ASSERT_NE(deleteButton, nullptr);
    ASSERT_NE(shareButton, nullptr);
    ASSERT_NE(manageMembersButton, nullptr);

    EXPECT_EQ(window.selectedProjectRole(), ProjectRole::Owner);
    EXPECT_TRUE(renameButton->isEnabled());
    EXPECT_TRUE(deleteButton->isEnabled());
    EXPECT_TRUE(shareButton->isEnabled());
    EXPECT_TRUE(manageMembersButton->isEnabled());
}

TEST(ProjectWindowActionTest, DoubleClickingAProjectRequestsProjectOpening) {
    ConnectedSockets sockets;
    ASSERT_TRUE(sockets.isReady());

    QSignalSpy messageSpy(sockets.serverPeer.get(), &QWebSocket::textMessageReceived);
    GestionProjets window(&sockets.client, 7, "alice");

    ASSERT_TRUE(signalReceived(messageSpy));
    messageSpy.clear();

    window.displayProjects({makeProject(42, "Alpha", ProjectRole::Owner)});
    auto* list = requiredProjectsList(window);
    ASSERT_NE(list, nullptr);

    auto* item = list->item(0);
    ASSERT_NE(item, nullptr);

    window.on_listProjects_itemDoubleClicked(item);

    ASSERT_TRUE(signalReceived(messageSpy));
    const QJsonObject root = takeLastMessage(messageSpy);
    const QJsonObject payload = root.value("payload").toObject();

    EXPECT_EQ(root.value("type").toString(), QString("req.project.join"));
    EXPECT_EQ(payload.value("projectId").toInt(), 42);
}

TEST(ProjectWindowActionTest, CreateProjectDialogSendsFixedBaseZoneAndScaleChosenByTheUser) {
    ConnectedSockets sockets;
    ASSERT_TRUE(sockets.isReady());

    QSignalSpy messageSpy(sockets.serverPeer.get(), &QWebSocket::textMessageReceived);
    GestionProjets window(&sockets.client, 7, "alice");

    ASSERT_TRUE(signalReceived(messageSpy));
    messageSpy.clear();

    QTimer::singleShot(0, []() {
        auto* nameDialog = waitForActiveDialog();
        ASSERT_NE(nameDialog, nullptr);

        auto* edit = nameDialog->findChild<QLineEdit*>();
        ASSERT_NE(edit, nullptr);
        edit->setText("Carte metrique");

        auto* okButton = buttonByText(nameDialog, "OK");
        ASSERT_NE(okButton, nullptr);
        okButton->click();

        QTimer::singleShot(0, []() {
            auto* creationDialog = waitForActiveDialog();
            ASSERT_NE(creationDialog, nullptr);

            auto* unitCombo = creationDialog->findChild<QComboBox*>();
            ASSERT_NE(unitCombo, nullptr);
            unitCombo->setCurrentText("Mètres");

            const auto spins = creationDialog->findChildren<QSpinBox*>();
            ASSERT_GE(spins.size(), 4);
            spins[0]->setValue(12);
            spins[1]->setValue(7);
            spins[2]->setValue(3);
            spins[3]->setValue(2);

            auto* okButton = buttonByText(creationDialog, "OK");
            ASSERT_NE(okButton, nullptr);
            okButton->click();
        });
    });

    window.on_btn_pcreate_clicked();

    ASSERT_TRUE(signalReceived(messageSpy));
    const QJsonObject root = takeLastMessage(messageSpy);
    const QJsonObject payload = root.value("payload").toObject();

    EXPECT_EQ(root.value("type").toString(), QString("req.project.create"));
    EXPECT_EQ(payload.value("name").toString(), QString("Carte metrique"));
    EXPECT_EQ(payload.value("userId").toInt(), 7);
    EXPECT_EQ(payload.value("mapWidthPx").toInt(), 8);
    EXPECT_EQ(payload.value("mapHeightPx").toInt(), 5);
    EXPECT_EQ(payload.value("scaleMeters").toInt(), 3);
    EXPECT_EQ(payload.value("scalePixels").toInt(), 2);
}

TEST(ProjectWindowActionTest, JoinProjectDialogSendsTheEnteredInvitationCode) {
    ConnectedSockets sockets;
    ASSERT_TRUE(sockets.isReady());

    QSignalSpy messageSpy(sockets.serverPeer.get(), &QWebSocket::textMessageReceived);
    GestionProjets window(&sockets.client, 7, "alice");

    ASSERT_TRUE(signalReceived(messageSpy));
    messageSpy.clear();

    QTimer::singleShot(0, []() {
        auto* joinDialog = waitForActiveDialog();
        ASSERT_NE(joinDialog, nullptr);

        auto* edit = joinDialog->findChild<QLineEdit*>();
        ASSERT_NE(edit, nullptr);
        edit->setText("CODE42");

        auto* joinButton = buttonByText(joinDialog, "Join");
        ASSERT_NE(joinButton, nullptr);
        joinButton->click();
    });

    window.on_btn_pjoin_clicked();

    ASSERT_TRUE(signalReceived(messageSpy));
    const QJsonObject root = takeLastMessage(messageSpy);
    const QJsonObject payload = root.value("payload").toObject();

    EXPECT_EQ(root.value("type").toString(), QString("req.member.join"));
    EXPECT_EQ(payload.value("userId").toInt(), 7);
    EXPECT_EQ(payload.value("code").toString(), QString("CODE42"));
}

TEST(ProjectWindowActionTest, ShareDialogUsesTheRoleSelectedByTheOwner) {
    ConnectedSockets sockets;
    ASSERT_TRUE(sockets.isReady());

    QSignalSpy messageSpy(sockets.serverPeer.get(), &QWebSocket::textMessageReceived);
    GestionProjets window(&sockets.client, 7, "alice");

    ASSERT_TRUE(signalReceived(messageSpy));
    messageSpy.clear();

    selectFirstProject(window, ProjectRole::Owner);

    QTimer::singleShot(0, []() {
        auto* shareDialog = waitForActiveDialog();
        ASSERT_NE(shareDialog, nullptr);

        auto* editorRadio = radioByText(shareDialog, "Editor");
        ASSERT_NE(editorRadio, nullptr);
        editorRadio->setChecked(true);

        auto* generateButton = buttonByText(shareDialog, "Générer le code");
        ASSERT_NE(generateButton, nullptr);
        generateButton->click();

        QTimer::singleShot(0, []() {
            auto* currentDialog = waitForActiveDialog();
            ASSERT_NE(currentDialog, nullptr);
            auto* closeButton = buttonByText(currentDialog, "Close");
            ASSERT_NE(closeButton, nullptr);
            closeButton->click();
        });
    });

    window.showShareDialog();

    ASSERT_TRUE(signalReceived(messageSpy));
    const QJsonObject root = takeLastMessage(messageSpy);
    const QJsonObject payload = root.value("payload").toObject();

    EXPECT_EQ(root.value("type").toString(), QString("req.project.share"));
    EXPECT_EQ(payload.value("userId").toInt(), 7);
    EXPECT_EQ(payload.value("projectId").toInt(), 42);
    EXPECT_EQ(payload.value("role").toString(), QString("editor"));
}

TEST(ProjectWindowPermissionsTest, OwnerCanOpenManageMembersDialogAndPopulateMemberList) {
    ConnectedSockets sockets;
    ASSERT_TRUE(sockets.isReady());

    QSignalSpy messageSpy(sockets.serverPeer.get(), &QWebSocket::textMessageReceived);
    GestionProjets window(&sockets.client, 7, "alice");

    ASSERT_TRUE(signalReceived(messageSpy));
    messageSpy.clear();

    selectFirstProject(window, ProjectRole::Owner);
    window.on_btn_manageMembers_clicked();

    ASSERT_TRUE(signalReceived(messageSpy));
    const QJsonObject root = takeLastMessage(messageSpy);
    const QJsonObject payload = root.value("payload").toObject();

    EXPECT_EQ(root.value("type").toString(), QString("req.project.members.list"));
    EXPECT_EQ(payload.value("projectId").toInt(), 42);

    auto* dialog = window.m_manageMembersDialog;
    ASSERT_NE(dialog, nullptr);

    QJsonArray members;
    members.append(QJsonObject{{"userId", 7}, {"username", "alice"}, {"role", "owner"}});
    members.append(QJsonObject{{"userId", 9}, {"username", "bob"}, {"role", "viewer"}});

    window.repo->onTextMessageReceived(jsonMessage("res.project.members.list_ok", {{"membersList", members}}));
    qApp->processEvents();

    auto* table = dialog->findChild<QTableWidget*>();
    ASSERT_NE(table, nullptr);
    ASSERT_EQ(table->rowCount(), 2);
    EXPECT_EQ(table->item(0, 1)->text(), QString("alice"));
    EXPECT_EQ(table->item(1, 1)->text(), QString("bob"));
}

TEST(ProjectWindowOpenProjectTest, OpensEditorWindowWithProjectDimensionsScaleAndUserIdentity) {
    ConnectedSockets sockets;
    ASSERT_TRUE(sockets.isReady());

    GestionProjets window(&sockets.client, 7, "alice");
    window.show();
    qApp->processEvents();

    window.repo->onTextMessageReceived(jsonMessage("res.project.joined",
                                                   {{"projectId", 42},
                                                    {"mapWidthPx", 1600},
                                                    {"mapHeightPx", 900},
                                                    {"scaleMeters", 12},
                                                    {"scalePixels", 3}}));
    qApp->processEvents();

    auto* editor = window.m_openEditorWindow.data();
    ASSERT_NE(editor, nullptr);
    EXPECT_FALSE(window.isVisible());
    EXPECT_EQ(editor->mapWidthPx(), 1600);
    EXPECT_EQ(editor->mapHeightPx(), 900);
    EXPECT_EQ(editor->scaleMeters(), 12);
    EXPECT_EQ(editor->scalePixels(), 3);
    EXPECT_EQ(editor->userId(), 7);
    EXPECT_EQ(editor->username(), QString("alice"));
    EXPECT_EQ(editor->ws(), &sockets.client);

    editor->close();
    qApp->processEvents();
    dismissOpenMessageBoxes();
}

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
    QApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
