#ifndef PROJET_WINDOW_H
#define PROJET_WINDOW_H

#include <QMainWindow>
#include <QListWidgetItem>
#include <QWebSocket>
#include <memory>       // pour stocker std::unique_ptr
#include <vector>

#include "gestion_projets_basiques.hpp"
#include "project_member.hpp"
#include "permission_management.hpp"
#include "role_dialog.hpp"

QT_BEGIN_NAMESPACE
namespace Ui {
class GestionProjets;
}
QT_END_NAMESPACE

class GestionProjets : public QMainWindow{
    Q_OBJECT
    
private:
    Ui::GestionProjets *ui;
    QWebSocket* m_webSocket;                                        // Pour communiquer avec le serveur
    std::unique_ptr<ProjectRepository> repo;                        // pour utiliser les methode de ProjectRepository + unique_ptr pour eviter copie

    int m_userId;
    int m_selectedProjectId = -1;
    ManageMembersDialog* m_manageMembersDialog = nullptr;

    void disableProjectActions();
    void updateButtonsFromRole(ProjectRole role);
    void updateUIForSelection();
    int selectedProjectId() const;
    ProjectRole selectedProjectRole() const;

public:
    // On garde la connexion active et l'ID de l'utilisateur
    explicit GestionProjets(QWebSocket* webSocket, int userId,QWidget *parent = nullptr);
    ~GestionProjets();

private slots:
    void on_btn_pcreate_clicked();
    void displayProjects(const std::vector<ProjectMetaData>& projects);
    void on_listProjects_itemDoubleClicked(QListWidgetItem *item);
    void on_btn_pdelete_clicked();
    void onLogoutTriggered();

    void on_btn_renameProject_clicked();
    void on_btn_share_clicked();
    void on_btn_manageMembers_clicked();

    void showShareDialog(const QString& link);

    void onProjectSelectionChanged();

};

#endif
