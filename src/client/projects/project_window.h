/////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
 * Fenêtre principale de gestion des projets de l'interface graphique.
 *
 * Responsabilités :
 * - afficher la liste des projets accessibles ;
 * - adapter les actions disponibles selon le rôle de l'utilisateur ;
 * - envoyer les requêtes liées aux projets via ProjectRepository ;
 * - ouvrir la fenêtre de gestion des membres pour le propriétaire.
 */
#ifndef PROJET_WINDOW_H
#define PROJET_WINDOW_H

#include <QMainWindow>
#include <QListWidgetItem>
#include <QWebSocket>
#include <QPointer>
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

class MainWindow;

class GestionProjets : public QMainWindow {
    Q_OBJECT

private:
    Ui::GestionProjets* ui;                         // Interface générée par Qt Designer
    QWebSocket* m_webSocket;                       // Connexion réseau déjà ouverte
    std::unique_ptr<ProjectRepository> repo;       // Intermédiaire client <-> serveur

    int m_userId;
    QString m_myUsername;                           //stocke le pseudo pour l'injecter dans MainWindow
    int m_selectedProjectId = -1;
    ManageMembersDialog* m_manageMembersDialog = nullptr;
    enum class PendingExportKind { None, Image, Archive };

    QPointer<MainWindow> m_openEditorWindow;
    int m_openProjectId = -1;
    int m_pendingDeletedProjectId = -1;
    int m_pendingExportProjectId = -1;
    PendingExportKind m_pendingExportKind = PendingExportKind::None;
    QString m_pendingExportFilePath;
    QString m_pendingExportProjectName;
    bool m_importingArchive = false;
    int m_pendingImportProjectId = -1;
    QString m_pendingImportedProjectName;
    QJsonObject m_pendingImportedArchive;

    /* Désactive et/ou cache les actions dépendant d'un projet sélectionné. */
    void disableProjectActions();

    /* Vide le panneau de détails quand aucun projet n'est sélectionné. */
    void clearSelectedProjectDetails();

    /* Remplit le panneau de détails avec les infos du projet sélectionné. */
    void updateSelectedProjectDetails();

    /* Applique le style visuel de la fenêtre de gestion des projets. */
    void applyProjectWindowStyle();

    /* Active les boutons autorisés selon le rôle sur le projet courant. */
    void updateButtonsFromRole(ProjectRole role);

    /* Met à jour l'état de l'interface quand la sélection change. */
    void updateUIForSelection();

    /* Retourne l'id du projet sélectionné dans la liste, ou -1 si aucun. */
    int selectedProjectId() const;

    /* Retourne le rôle de l'utilisateur sur le projet sélectionné. */
    ProjectRole selectedProjectRole() const;

public:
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
    void on_btn_pjoin_clicked();

    void on_btn_manageMembers_clicked();

    void onImportProjectTriggered();
    void on_btn_leaveProject_clicked();
    void on_btn_duplicateProject_clicked();
    void on_btn_exportProject_clicked();

    /* helper pour share_clicked */
    void showShareDialog();
    void onProjectSelectionChanged();
    };

#endif