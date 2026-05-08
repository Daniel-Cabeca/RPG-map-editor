#include "role_dialog.hpp"
#include "project_member.hpp"

#include <QVBoxLayout>
#include <QHeaderView>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QComboBox>
#include <QPushButton>
#include <QMessageBox>
#include <QHBoxLayout>

// ============================================================================
// Construction de la boîte de dialogue de gestion des membres
// ============================================================================

ManageMembersDialog::ManageMembersDialog(int projectId, int currentUserId, QWidget* parent)
    : QDialog(parent)
    , m_projectId(projectId)
    , m_currentUserId(currentUserId)
{
    // Construit l'interface graphique de la fenêtre
    buildUi();
}

// ============================================================================
// Construction de l'interface utilisateur
// ============================================================================

void ManageMembersDialog::buildUi()
{
    // Configure les propriétés générales de la boîte de dialogue
    setWindowTitle("Gérer les membres");
    resize(600, 400);

    auto* layout = new QVBoxLayout(this);

    // Tableau principal affichant la liste des membres du projet
    m_table = new QTableWidget(this);
    m_table->setColumnCount(3);
    m_table->setHorizontalHeaderLabels({"Nom", "Rôle", "Action"});
    m_table->horizontalHeader()->setStretchLastSection(true);

    // Le tableau sert uniquement d'affichage et de contrôle via widgets,
    // pas d'édition directe du texte des cellules.
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionMode(QAbstractItemView::NoSelection);
    m_table->verticalHeader()->setVisible(false);

    layout->addWidget(m_table);
}


// ============================================================================
// Remplissage du tableau des membres
// ============================================================================

void ManageMembersDialog::setMembers(const std::vector<ProjectMember>& members)
{
    // Réinitialise entièrement le tableau avant de le reconstruire
    m_table->setRowCount(0);

    for (int row = 0; row < static_cast<int>(members.size()); ++row) {
        const auto& member = members[row];
        m_table->insertRow(row);

        // Colonne 0 : nom du membre
        m_table->setItem(row, 0, new QTableWidgetItem(member.username));

        // Colonne 1 : rôle
        auto* combo = new QComboBox(m_table);
        combo->addItem("owner",  static_cast<int>(ProjectRole::Owner));
        combo->addItem("editor", static_cast<int>(ProjectRole::Editor));
        combo->addItem("viewer", static_cast<int>(ProjectRole::Viewer));
        combo->setCurrentIndex(combo->findData(static_cast<int>(member.role)));

        if (member.userId == m_currentUserId && member.role == ProjectRole::Owner) {
            combo->setEnabled(false);
        }

        m_table->setCellWidget(row, 1, combo);

        // Colonne 2 : action
        auto* removeBtn = new QPushButton("Retirer", m_table);

        if (member.userId == m_currentUserId && member.role == ProjectRole::Owner) {
            removeBtn->setEnabled(false);
        }

        m_table->setCellWidget(row, 2, removeBtn);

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