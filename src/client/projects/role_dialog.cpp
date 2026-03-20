#include "role_dialog.hpp"

#include <QVBoxLayout>
#include <QHeaderView>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QComboBox>
#include <QPushButton>
#include <QMessageBox>
#include <QHBoxLayout>

ManageMembersDialog::ManageMembersDialog(int projectId, int currentUserId, QWidget* parent)
    : QDialog(parent)
    , m_projectId(projectId)
    , m_currentUserId(currentUserId)
{
    buildUi();
}

void ManageMembersDialog::buildUi()
{
    setWindowTitle("Gérer les membres");
    resize(600, 400);

    auto* layout = new QVBoxLayout(this);

    m_table = new QTableWidget(this);
    m_table->setColumnCount(4);
    m_table->setHorizontalHeaderLabels({"ID", "Nom", "Rôle", "Action"});
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionMode(QAbstractItemView::NoSelection);
    m_table->verticalHeader()->setVisible(false);

    layout->addWidget(m_table);
}

QString ManageMembersDialog::roleToString(ProjectRole role) const
{
    switch (role) {
        case ProjectRole::Owner:  return "owner";
        case ProjectRole::Editor: return "editor";
        case ProjectRole::Viewer: return "viewer";
    }
    return "Viewer";
}

void ManageMembersDialog::setMembers(const std::vector<ProjectMember>& members)
{
    m_table->setRowCount(0);

    for (int row = 0; row < static_cast<int>(members.size()); ++row) {
        const auto& member = members[row];
        m_table->insertRow(row);

        m_table->setItem(row, 0, new QTableWidgetItem(QString::number(member.userId)));
        m_table->setItem(row, 1, new QTableWidgetItem(member.username));

        auto* combo = new QComboBox(m_table);
        combo->addItem("owner",  static_cast<int>(ProjectRole::Owner));
        combo->addItem("editor", static_cast<int>(ProjectRole::Editor));
        combo->addItem("viewer", static_cast<int>(ProjectRole::Viewer));
        combo->setCurrentIndex(combo->findData(static_cast<int>(member.role)));

        // Empêcher de modifier soi-même le owner courant
        if (member.userId == m_currentUserId && member.role == ProjectRole::Owner) {
            combo->setEnabled(false);
        }

        m_table->setCellWidget(row, 2, combo);

        auto* removeBtn = new QPushButton("Retirer", m_table);

        if (member.userId == m_currentUserId && member.role == ProjectRole::Owner) {
            removeBtn->setEnabled(false);
        }

        m_table->setCellWidget(row, 3, removeBtn);

        connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [this, combo, member](int) {
                    ProjectRole newRole = static_cast<ProjectRole>(combo->currentData().toInt());
                    emit roleChangeRequested(m_projectId, member.userId, newRole);
                });

        connect(removeBtn, &QPushButton::clicked, this, [this, member]() {
            auto rep = QMessageBox::question(
                this,
                "Retirer l'accès",
                "Supprimer l'accès de " + member.username + " ?",
                QMessageBox::Yes | QMessageBox::No
            );

            if (rep == QMessageBox::Yes) {
                emit removeMemberRequested(m_projectId, member.userId);
            }
        });
    }

    m_table->resizeColumnsToContents();
}