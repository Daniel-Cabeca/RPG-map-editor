#include <gtest/gtest.h>

#include <QApplication>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QMessageBox>
#include <QPushButton>
#include <QAbstractButton>
#include <QTableWidget>
#include <QTimer>

#include "role_dialog.hpp"
#include "project_member.hpp"

namespace {

ProjectMember makeMember(int userId, const QString& username, ProjectRole role) {
    ProjectMember member;
    member.userId = userId;
    member.username = username;
    member.role = role;
    return member;
}

QTableWidget* requiredTable(ManageMembersDialog& dialog) {
    auto* table = dialog.findChild<QTableWidget*>();
    EXPECT_NE(table, nullptr);
    return table;
}

QComboBox* requiredRoleCombo(QTableWidget* table, int row) {
    auto* combo = qobject_cast<QComboBox*>(table->cellWidget(row, 2));
    EXPECT_NE(combo, nullptr);
    return combo;
}

QPushButton* requiredRemoveButton(QTableWidget* table, int row) {
    auto* button = qobject_cast<QPushButton*>(table->cellWidget(row, 3));
    EXPECT_NE(button, nullptr);
    return button;
}

int rowForUserId(QTableWidget* table, int userId) {
    for (int row = 0; row < table->rowCount(); ++row) {
        auto* item = table->item(row, 0);
        if (item != nullptr && item->text().toInt() == userId) {
            return row;
        }
    }
    return -1;
}

void answerActiveQuestionBox(QMessageBox::StandardButton answer, int timeoutMs = 2000) {
    QElapsedTimer timer;
    timer.start();

    while (timer.elapsed() < timeoutMs) {
        qApp->processEvents();
        if (auto* box = qobject_cast<QMessageBox*>(qApp->activeModalWidget())) {
            if (QAbstractButton* button = box->button(answer)) {
                button->click();
            } else {
                box->done(static_cast<int>(answer));
            }
            qApp->processEvents();
            return;
        }
    }

    ADD_FAILURE() << "No active QMessageBox appeared in time";
}

} // namespace

// TEST(RoleDialogDisplayTest, ListsAllMembersWithProjectRolesFromSpecification) {
//     ManageMembersDialog dialog(77, 1);

//     dialog.setMembers({
//         makeMember(1, "alice", ProjectRole::Owner),
//         makeMember(2, "bob", ProjectRole::Editor),
//         makeMember(3, "carol", ProjectRole::Viewer)
//     });

//     auto* table = requiredTable(dialog);
//     ASSERT_NE(table, nullptr);

//     EXPECT_EQ(table->rowCount(), 3);
//     EXPECT_EQ(table->columnCount(), 4);

//     EXPECT_EQ(table->item(0, 0)->text(), QString("1"));
//     EXPECT_EQ(table->item(0, 1)->text(), QString("alice"));
//     EXPECT_EQ(table->item(1, 0)->text(), QString("2"));
//     EXPECT_EQ(table->item(1, 1)->text(), QString("bob"));
//     EXPECT_EQ(table->item(2, 0)->text(), QString("3"));
//     EXPECT_EQ(table->item(2, 1)->text(), QString("carol"));

//     auto* ownerCombo = requiredRoleCombo(table, 0);
//     auto* editorCombo = requiredRoleCombo(table, 1);
//     auto* viewerCombo = requiredRoleCombo(table, 2);

//     ASSERT_NE(ownerCombo, nullptr);
//     ASSERT_NE(editorCombo, nullptr);
//     ASSERT_NE(viewerCombo, nullptr);

//     EXPECT_EQ(ownerCombo->currentText(), QString("owner"));
//     EXPECT_EQ(editorCombo->currentText(), QString("editor"));
//     EXPECT_EQ(viewerCombo->currentText(), QString("viewer"));

//     EXPECT_EQ(ownerCombo->count(), 3);
//     EXPECT_EQ(ownerCombo->itemText(0), QString("owner"));
//     EXPECT_EQ(ownerCombo->itemText(1), QString("editor"));
//     EXPECT_EQ(ownerCombo->itemText(2), QString("viewer"));
// }

// TEST(RoleDialogProtectionTest, CurrentOwnerCannotDemoteOrRemoveSelf) {
//     ManageMembersDialog dialog(77, 1);

//     dialog.setMembers({
//         makeMember(1, "alice", ProjectRole::Owner),
//         makeMember(2, "bob", ProjectRole::Editor)
//     });

//     auto* table = requiredTable(dialog);
//     ASSERT_NE(table, nullptr);

//     const int ownerRow = rowForUserId(table, 1);
//     ASSERT_GE(ownerRow, 0);

//     auto* ownerCombo = requiredRoleCombo(table, ownerRow);
//     auto* ownerRemoveButton = requiredRemoveButton(table, ownerRow);

//     ASSERT_NE(ownerCombo, nullptr);
//     ASSERT_NE(ownerRemoveButton, nullptr);

//     EXPECT_FALSE(ownerCombo->isEnabled());
//     EXPECT_FALSE(ownerRemoveButton->isEnabled());
// }

// TEST(RoleDialogSignalTest, ChangingRoleRequestsPermissionUpdate) {
//     ManageMembersDialog dialog(77, 1);
//     dialog.setMembers({
//         makeMember(1, "alice", ProjectRole::Owner),
//         makeMember(2, "bob", ProjectRole::Viewer)
//     });

//     auto* table = requiredTable(dialog);
//     ASSERT_NE(table, nullptr);

//     const int bobRow = rowForUserId(table, 2);
//     ASSERT_GE(bobRow, 0);

//     auto* bobCombo = requiredRoleCombo(table, bobRow);
//     ASSERT_NE(bobCombo, nullptr);
//     ASSERT_TRUE(bobCombo->isEnabled());

//     bool emitted = false;
//     int capturedProjectId = -1;
//     int capturedUserId = -1;
//     ProjectRole capturedRole = ProjectRole::Unknown;

//     QObject::connect(&dialog, &ManageMembersDialog::roleChangeRequested, &dialog,
//                      [&](int projectId, int targetUserId, ProjectRole newRole) {
//                          emitted = true;
//                          capturedProjectId = projectId;
//                          capturedUserId = targetUserId;
//                          capturedRole = newRole;
//                      });

//     bobCombo->setCurrentIndex(bobCombo->findData(static_cast<int>(ProjectRole::Editor)));
//     qApp->processEvents();

//     EXPECT_TRUE(emitted);
//     EXPECT_EQ(capturedProjectId, 77);
//     EXPECT_EQ(capturedUserId, 2);
//     EXPECT_EQ(capturedRole, ProjectRole::Editor);
// }

// TEST(RoleDialogSignalTest, RemovingMemberAfterConfirmationRequestsAccessRemoval) {
//     ManageMembersDialog dialog(77, 1);
//     dialog.setMembers({
//         makeMember(1, "alice", ProjectRole::Owner),
//         makeMember(2, "bob", ProjectRole::Editor)
//     });

//     auto* table = requiredTable(dialog);
//     ASSERT_NE(table, nullptr);

//     const int bobRow = rowForUserId(table, 2);
//     ASSERT_GE(bobRow, 0);

//     auto* bobRemoveButton = requiredRemoveButton(table, bobRow);
//     ASSERT_NE(bobRemoveButton, nullptr);
//     ASSERT_TRUE(bobRemoveButton->isEnabled());

//     bool emitted = false;
//     int capturedProjectId = -1;
//     int capturedUserId = -1;

//     QObject::connect(&dialog, &ManageMembersDialog::removeMemberRequested, &dialog,
//                      [&](int projectId, int targetUserId) {
//                          emitted = true;
//                          capturedProjectId = projectId;
//                          capturedUserId = targetUserId;
//                      });

//     QTimer::singleShot(0, []() {
//         answerActiveQuestionBox(QMessageBox::Yes);
//     });

//     bobRemoveButton->click();
//     qApp->processEvents();

//     EXPECT_TRUE(emitted);
//     EXPECT_EQ(capturedProjectId, 77);
//     EXPECT_EQ(capturedUserId, 2);
// }

// TEST(RoleDialogSignalTest, RefusingRemovalDoesNotEmitAccessRemovalRequest) {
//     ManageMembersDialog dialog(77, 1);
//     dialog.setMembers({
//         makeMember(1, "alice", ProjectRole::Owner),
//         makeMember(2, "bob", ProjectRole::Editor)
//     });

//     auto* table = requiredTable(dialog);
//     ASSERT_NE(table, nullptr);

//     const int bobRow = rowForUserId(table, 2);
//     ASSERT_GE(bobRow, 0);

//     auto* bobRemoveButton = requiredRemoveButton(table, bobRow);
//     ASSERT_NE(bobRemoveButton, nullptr);

//     bool emitted = false;

//     QObject::connect(&dialog, &ManageMembersDialog::removeMemberRequested, &dialog,
//                      [&](int, int) { emitted = true; });

//     QTimer::singleShot(0, []() {
//         answerActiveQuestionBox(QMessageBox::No);
//     });

//     bobRemoveButton->click();
//     qApp->processEvents();

//     EXPECT_FALSE(emitted);
// }

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
    QApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
