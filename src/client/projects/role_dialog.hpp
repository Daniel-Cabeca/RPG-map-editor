///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/* Cette classe est juste une partition du code de l'interface graphique de la boite de dialogue de gestion des membres(disponible seulement aux owners) 
    C'est une classe ui specialisee 
*/

#pragma once

#include "project_member.hpp"

#include <QDialog>
#include <QVector>

class QTableWidget;


class ManageMembersDialog : public QDialog{
    Q_OBJECT

private:
    int m_projectId;
    int m_currentUserId;
    QTableWidget* m_table = nullptr;

    void buildUi();
    QString roleToString(ProjectRole role) const;

public:
    explicit ManageMembersDialog(int projectId, int currentUserId, QWidget* parent = nullptr);

    void setMembers(const std::vector<ProjectMember>& members);

signals:
    void roleChangeRequested(int projectId, int targetUserId, ProjectRole newRole);
    void removeMemberRequested(int projectId, int targetUserId);
};