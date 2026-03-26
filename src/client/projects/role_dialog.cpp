#include "role_dialog.hpp"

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
    m_table->setColumnCount(4);
    m_table->setHorizontalHeaderLabels({"ID", "Nom", "Rôle", "Action"});
    m_table->horizontalHeader()->setStretchLastSection(true);

    // Le tableau sert uniquement d'affichage et de contrôle via widgets,
    // pas d'édition directe du texte des cellules.
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionMode(QAbstractItemView::NoSelection);
    m_table->verticalHeader()->setVisible(false);

    layout->addWidget(m_table);
}

// ============================================================================
// Conversion d'un rôle en chaîne de caractères
// ============================================================================

QString ManageMembersDialog::roleToString(ProjectRole role) const
{
    switch (role) {
        case ProjectRole::Owner:  return "owner";
        case ProjectRole::Editor: return "editor";
        case ProjectRole::Viewer: return "viewer";
    }

    // Valeur de repli si un rôle inattendu apparaît
    return "Viewer";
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

        // Colonnes informatives : identifiant et nom du membre
        m_table->setItem(row, 0, new QTableWidgetItem(QString::number(member.userId)));
        m_table->setItem(row, 1, new QTableWidgetItem(member.username));

        // Menu déroulant permettant de modifier le rôle du membre
        auto* combo = new QComboBox(m_table);
        combo->addItem("owner",  static_cast<int>(ProjectRole::Owner));
        combo->addItem("editor", static_cast<int>(ProjectRole::Editor));
        combo->addItem("viewer", static_cast<int>(ProjectRole::Viewer));
        combo->setCurrentIndex(combo->findData(static_cast<int>(member.role)));

        // Empêche le propriétaire courant de se retirer lui-même son rôle,
        // ce qui éviterait de laisser le projet sans owner.
        if (member.userId == m_currentUserId && member.role == ProjectRole::Owner) {
            combo->setEnabled(false);
        }

        m_table->setCellWidget(row, 2, combo);

        // Bouton permettant de retirer l'accès du membre au projet
        auto* removeBtn = new QPushButton("Retirer", m_table);

        // Même protection : le owner courant ne peut pas se supprimer lui-même
        if (member.userId == m_currentUserId && member.role == ProjectRole::Owner) {
            removeBtn->setEnabled(false);
        }

        m_table->setCellWidget(row, 3, removeBtn);

        // Lorsqu'un nouveau rôle est sélectionné, la boîte de dialogue ne modifie
        // pas directement les données : elle émet simplement un signal vers la
        // couche supérieure qui traitera la requête.
        connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [this, combo, member](int) {
                    ProjectRole newRole = static_cast<ProjectRole>(combo->currentData().toInt());
                    emit roleChangeRequested(m_projectId, member.userId, newRole);
                });

        // Avant de retirer un membre, on demande une confirmation explicite
        // à l'utilisateur pour éviter une suppression involontaire.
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

    // Ajuste la largeur des colonnes au contenu inséré
    m_table->resizeColumnsToContents();
}
