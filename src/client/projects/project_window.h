#ifndef PROJET_WINDOW_H
#define PROJET_WINDOW_H

#include <QMainWindow>
#include <QListWidgetItem>
#include <QWebSocket>
#include <memory>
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

class GestionProjets : public QMainWindow {
    Q_OBJECT

private:
    Ui::GestionProjets *ui;
    QWebSocket* m_webSocket;
    std::unique_ptr<ProjectRepository> repo;

    int m_userId;
    QString m_myUsername;          // FIX: stocke le pseudo pour l'injecter dans MainWindow
    int m_selectedProjectId = -1;
    ManageMembersDialog* m_manageMembersDialog = nullptr;

    void disableProjectActions();
    void updateButtonsFromRole(ProjectRole role);
    void updateUIForSelection();
    int selectedProjectId() const;
    ProjectRole selectedProjectRole() const;

public:
    // FIX: constructeur étendu avec username
    explicit GestionProjets(QWebSocket* webSocket, int userId, const QString& username, QWidget *parent = nullptr);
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

    void showShareDialog(const QString& initialCode);

    void onProjectSelectionChanged();
};

#endif