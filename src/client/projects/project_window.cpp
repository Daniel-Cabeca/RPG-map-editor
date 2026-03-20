#include <QInputDialog>
#include <QMessageBox>
#include <QListWidget>
#include <QListWidgetItem>
#include <QTableWidget>
#include <QHeaderView>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QAction>
#include <QUrl>

#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QClipboard>
#include <QGuiApplication>
#include <QDoubleSpinBox>
#include <QAbstractSpinBox>

namespace {

void applyDialogTheme(QDialog& dialog)
{
    dialog.setModal(true);
    dialog.setFixedWidth(420);
    dialog.setStyleSheet(R"(
        QDialog {
            background-color: #1e1f22;
        }

        QLabel {
            color: #f2f4f8;
            background: transparent;
            font-family: "Segoe UI";
            font-size: 13px;
        }

        QLineEdit, QDoubleSpinBox {
            background-color: #23252b;
            color: #f2f4f8;
            border: 1px solid #3d414b;
            border-radius: 8px;
            padding: 8px 10px;
            min-height: 38px;
            selection-background-color: #4f8cff;
            selection-color: white;
            font-family: "Segoe UI";
            font-size: 13px;
        }

        QLineEdit:focus, QDoubleSpinBox:focus {
            border: 1px solid #4f8cff;
            background-color: #262930;
        }

        QPushButton {
            background-color: #353840;
            color: #f2f4f8;
            border: 1px solid #444854;
            border-radius: 8px;
            padding: 6px 14px;
            min-height: 34px;
            min-width: 96px;
            font-family: "Segoe UI";
            font-size: 13px;
            font-weight: 500;
        }

        QPushButton:hover {
            background-color: #404552;
            border: 1px solid #4f8cff;
        }

        QPushButton:pressed {
            background-color: #2f333b;
        }
    )");
}

bool askProjectText(QWidget* parent, const QString& windowTitle, const QString& labelText,
                    const QString& placeholder, QString& value)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(windowTitle);
    applyDialogTheme(dialog);

    auto* layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(18, 18, 18, 18);
    layout->setSpacing(10);

    auto* label = new QLabel(labelText, &dialog);
    label->setWordWrap(true);
    layout->addWidget(label);

    auto* edit = new QLineEdit(&dialog);
    edit->setPlaceholderText(placeholder);
    edit->setText(value);
    edit->selectAll();
    layout->addWidget(edit);

    auto* buttons = new QHBoxLayout();
    buttons->addStretch();

    auto* okButton = new QPushButton("OK", &dialog);
    auto* cancelButton = new QPushButton("Annuler", &dialog);
    okButton->setDefault(true);

    buttons->addWidget(okButton);
    buttons->addWidget(cancelButton);
    layout->addLayout(buttons);

    QObject::connect(okButton, &QPushButton::clicked, &dialog, &QDialog::accept);
    QObject::connect(cancelButton, &QPushButton::clicked, &dialog, &QDialog::reject);

    edit->setFocus();

    if (dialog.exec() != QDialog::Accepted) {
        return false;
    }

    value = edit->text().trimmed();
    return true;
}

bool askProjectScale(QWidget* parent, double& value)
{
    QDialog dialog(parent);
    dialog.setWindowTitle("Créer un projet");
    applyDialogTheme(dialog);

    auto* layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(18, 18, 18, 18);
    layout->setSpacing(10);

    auto* label = new QLabel("Échelle (mètres par pixel) :", &dialog);
    label->setWordWrap(true);
    layout->addWidget(label);

    auto* spin = new QDoubleSpinBox(&dialog);
    spin->setDecimals(4);
    spin->setRange(0.0001, 1000000.0);
    spin->setValue(value);
    spin->setSingleStep(0.1);
    spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
    layout->addWidget(spin);

    auto* buttons = new QHBoxLayout();
    buttons->addStretch();

    auto* okButton = new QPushButton("OK", &dialog);
    auto* cancelButton = new QPushButton("Annuler", &dialog);
    okButton->setDefault(true);

    buttons->addWidget(okButton);
    buttons->addWidget(cancelButton);
    layout->addLayout(buttons);

    QObject::connect(okButton, &QPushButton::clicked, &dialog, &QDialog::accept);
    QObject::connect(cancelButton, &QPushButton::clicked, &dialog, &QDialog::reject);

    spin->setFocus();
    spin->selectAll();

    if (dialog.exec() != QDialog::Accepted) {
        return false;
    }

    value = spin->value();
    return true;
}

} // namespace

#include "project_window.h"
#include "gestion_projets_basiques.hpp"
#include "editor/mainwindow.h"
#include "./ui_project_window.h"
#include "projects/ui_project_window.h"

#include "projects/project_member.hpp"
#include "projects/role_dialog.hpp"




/* COMMENTAIRE: 
    stocker le rôle dans displayProjects() te permet d’avoir un rôle différent pour chaque projet.
    En pratique, ça veut dire que ton ProjectMetaData (struct pour communiquer avec le serveur) devrait contenir aussi le rôle du user courant sur ce projet.
    Ensuite displayProjects() copie cette info dans le QListWidgetItem.
*/
/////////////fonctions pour lister les projets/////////////////
static QTableWidget* findProjectsTable(QWidget* root)
{
    if (auto* t = root->findChild<QTableWidget*>("tableProjects")) return t;
    if (auto* t = root->findChild<QTableWidget*>("tblProjects")) return t;
    if (auto* t = root->findChild<QTableWidget*>("tableWidget")) return t;
    return nullptr;
}

static QListWidget* findProjectsList(QWidget* root)
{
    if (auto* l = root->findChild<QListWidget*>("listProjects")) return l;
    if (auto* l = root->findChild<QListWidget*>("lstProjects")) return l;
    return nullptr;
}
///////////////////////////////////////////////////////////////

GestionProjets::GestionProjets(QWebSocket* webSocket, int userId, QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::GestionProjets)
    , m_webSocket(webSocket)
    , m_userId(userId) 
    , repo(std::make_unique<ProjectRepository>(m_webSocket, userId, this))
    
{
    
    ui->setupUi(this);
    
    //ui->btn_share->hide();                                                   //cache bouton partager si aucun projet choisit

    disableProjectActions();

    connect(ui->listProjects, &QListWidget::itemSelectionChanged, this, &GestionProjets::onProjectSelectionChanged);


    // Action de déconnexion dans la barre de menu
    auto* logoutAction = new QAction(tr("Déconnexion"), this);
    ui->menubar->addAction(logoutAction);
    connect(logoutAction, &QAction::triggered, this, &GestionProjets::onLogoutTriggered);

    connect(repo.get(), &ProjectRepository::networkError, this, [this](const QString& msg){QMessageBox::warning(this, "Erreur", msg);});    //gestion d'erreur
    connect(m_webSocket, &QWebSocket::textMessageReceived, repo.get(), &ProjectRepository::onTextMessageReceived, Qt::UniqueConnection);
    connect(repo.get(), &ProjectRepository::projectCreated, this, [this](const ProjectId& id){

        //refresh la liste
        repo->sendRequest_projectlist();

        //popup
        QMessageBox::information(this, "Succès", "Projet créé !");
    });

    connect(repo.get(), &ProjectRepository::projectListReceived,this, [this](const std::vector<ProjectMetaData>& list){displayProjects(list);});

    connect(repo.get(), &ProjectRepository::projectDeleted, this, [this](bool success){

        if (!success) {
            QMessageBox::warning(this, "Suppression", "Suppression échouée.");
            return;
        }

        //Refresh depuis le serveur
        repo->sendRequest_projectlist();                                                    
        QMessageBox::information(this, "Suppression", "Projet supprimé !");
    });

    connect(repo.get(), &ProjectRepository::projectOpened, this, [this](int id, double metersPerPixel){

        // Ouvre l'éditeur puis permet de revenir au menu des projets.

        MainWindow* mainWindow = new MainWindow(metersPerPixel, this);        //this = GestionProjets (parent)
        mainWindow->setAttribute(Qt::WA_DeleteOnClose, true);
        mainWindow->setWs(m_webSocket); //transmet le websocket actif

        // Revenir ici quand l'éditeur se ferme
        connect(mainWindow, &QObject::destroyed, this, [this]() {
            this->show();
        });

        this->hide();
        mainWindow->show();                                             //Ouvre une nouvelle fenêtre
    });

    
    connect(repo.get(), &ProjectRepository::projectRenamed, this, [this](bool success){
        if (!success) {
        QMessageBox::warning(this, "Renommage", "Renommage échoué.");
        return;
        }
        
        //Refresh depuis le serveur
        repo->sendRequest_projectlist();                                                    
        QMessageBox::information(this, "Renommage", "Projet renommé !");                
    });

    // connect(ui->btn_share, &QPushButton::clicked, this, &GestionProjets::on_btn_share_clicked);

    connect(ui->listProjects, &QListWidget::itemSelectionChanged, this, [this]() {       //POTENTIELLEMENT A SUPP car 2 logiques pour btn similaires (updateUIForSelection)
            bool hasSelection = (ui->listProjects->currentItem() != nullptr);
            ui->btn_renameProject->setVisible(hasSelection);
            ui->btn_share->setVisible(hasSelection);
            ui->btn_manageMembers->setVisible(hasSelection);
    });

    connect(repo.get(), &ProjectRepository::membersListReceived, this, [this](const std::vector<ProjectMember>& members){
        qDebug() << "Members list received:" << members.size();

        if (!m_manageMembersDialog) return;

        m_manageMembersDialog->setMembers(members);
        m_manageMembersDialog->show();
        m_manageMembersDialog->raise();
        m_manageMembersDialog->activateWindow();
    });

    
    connect(repo.get(), &ProjectRepository::memberRoleUpdated, this, [this](bool success){
        if (!success) {
            QMessageBox::warning(this, "Permissions", "Le changement de rôle a échoué.");
            return;
        }

        QMessageBox::information(this, "Permissions", "Rôle mis à jour.");
        
        
        ProjectId projectId = selectedProjectId();
        if (projectId != -1) {
            repo->sendRequest_projectMemberslist(projectId);                            // Refresh de la liste des membres du projet actuellement sélectionné
        }

    
        repo->sendRequest_projectlist();                                                // Refresh aussi la liste des projets , utile si le rôle du user courant a changé sur un projet
    });

    
    connect(repo.get(), &ProjectRepository::memberRemoved, this, [this](bool success){
        if (!success) {
            QMessageBox::warning(this, "Permissions", "La suppression du membre a échoué.");
            return;
        }

        QMessageBox::information(this, "Permissions", "Membre supprimé du projet.");

        ProjectId projectId = selectedProjectId();
        if (projectId != -1) {
            repo->sendRequest_projectMemberslist(projectId);                            //Refresh de la liste des membres
        }

        repo->sendRequest_projectlist();
    });
        



    disableProjectActions();
    m_selectedProjectId = -1;

    repo->sendRequest_projectlist();                                                //refresh la liste
    onProjectSelectionChanged();                                                         //cases grisees
}

GestionProjets::~GestionProjets()
{
    delete ui;
}


/* Desactive les boutons de gestion de projets & cache les boutons de role */
void GestionProjets::disableProjectActions()
{
    ui->btn_renameProject->setEnabled(false);
    ui->btn_pdelete->setEnabled(false);
    ui->btn_share->setEnabled(false);
    ui->btn_manageMembers->setEnabled(false);

    ui->btn_renameProject->hide();                                                  //cache bouton rename
    ui->btn_share->hide();
    ui->btn_manageMembers->hide();
    
}

/* affiche les boutons de gestion de projets en fonction du role */
void GestionProjets::updateButtonsFromRole(ProjectRole role)
{
    ui->btn_renameProject->setVisible(true);
    ui->btn_share->setVisible(true);
    ui->btn_manageMembers->setVisible(true);

    ui->btn_renameProject->setEnabled(Permissions::canRename(role));
    ui->btn_pdelete->setEnabled(Permissions::canDelete(role));
    ui->btn_share->setEnabled(Permissions::canShare(role));
    ui->btn_manageMembers->setEnabled(Permissions::canManagePermissions(role));
}

/* Retourne l'id du projet selectionne */
int GestionProjets::selectedProjectId() const
{
    QListWidgetItem* item = ui->listProjects->currentItem();
    if (!item) return -1;


    return item->data(Qt::UserRole).toInt();
}

/* Retourne le rôle du projet selectionne */
ProjectRole GestionProjets::selectedProjectRole() const
{
    QListWidgetItem* item = ui->listProjects->currentItem();
    if (!item) return ProjectRole::Viewer;

    // temporaire pour test local
    // plus tard: lire le vrai rôle depuis ProjectMember                                                  ////////////////////////////////////////////
    return static_cast<ProjectRole>(item->data(Qt::UserRole + 1).toInt());                                 //a decommenter si serv marche    ProjectRole = enum (role)
    //return ProjectRole::Owner;
}

/* Met a jour l'interface en fonction du projet selectionne */
void GestionProjets::updateUIForSelection()
{
    m_selectedProjectId = selectedProjectId();

    if (m_selectedProjectId == -1) {
        disableProjectActions();
        return;
    }
    updateButtonsFromRole(selectedProjectRole());
}

/////////////////////////////////////////////////////////////////
void GestionProjets::onProjectSelectionChanged()
{
    updateUIForSelection();
    
}
/////////////////////////////////////////////////////////////////

/* apres click, envoie create request */
void GestionProjets::on_btn_pcreate_clicked()
{
    QString name;
    if (!askProjectText(this, "Créer un projet", "Nom du projet :", "Entrez le nom du projet", name)) {
        return;
    }

    if (name.isEmpty()) {
        QMessageBox::warning(this, "Création", "Le nom du projet ne peut pas être vide.");
        return;
    }

    double metersPerPixel = 1.0;
    if (!askProjectScale(this, metersPerPixel)) {
        return;
    }

    repo->sendRequest_create(name.toStdString(), metersPerPixel);
}


/* Affiche la liste des projets */
void GestionProjets::displayProjects(const std::vector<ProjectMetaData>& projects)
{
    // ===== QTableWidget =====
    if (QTableWidget* table = findProjectsTable(this)) {
        table->clear();
        table->setColumnCount(2);
        table->setHorizontalHeaderLabels({"ID", "Nom"});
        table->setRowCount((int)projects.size());

        for (int row = 0; row < (int)projects.size(); ++row) {
            const auto& p = projects[row];

            table->setItem(row, 0,
                new QTableWidgetItem(QString::number(p.id)));

            table->setItem(row, 1,
                new QTableWidgetItem(QString::fromStdString(p.name)));
        }

        table->resizeColumnsToContents();
        table->horizontalHeader()->setStretchLastSection(true);
    }

    // ===== QListWidget =====
    if (QListWidget* list = findProjectsList(this)) {
        list->clear();
        ui->btn_renameProject->hide();                                          //cache bouton rename

        for (const auto& p : projects) {
            auto* item = new QListWidgetItem(
                QString::fromStdString(p.name)
            );

            // on stocke toujours l'id caché                                                    userRole est une cle de Qt qui permet de stocker des infos dans l'objet ui QListWidgetItem
            item->setData(Qt::UserRole, p.id);                                                      //UserRole = id du projet       (bis pour optimiser et +lisibilite: enum ProjectItemDataRole { ProjectIdRole = Qt::UserRole, ProjectRoleData = Qt::UserRole + 1};)
            item->setData(Qt::UserRole + 1, static_cast<int>(p.role));                        //UserRole + 1 = role
            list->addItem(item);
        }
    }

    disableProjectActions();
    m_selectedProjectId = -1;



    // --- PAS NÉCESSAIRE ---
    // if (projects.empty()) {
    //     QMessageBox::information(this, "Liste", "Aucun projet trouvé.");
    // }    
}


/* apres click, envoie join request */
void GestionProjets::on_listProjects_itemDoubleClicked(QListWidgetItem *item)
{
    int id = item->data(Qt::UserRole).toInt();
    repo->sendRequest_join(id);

    
}

/* apres click, envoie delete request */
void GestionProjets::on_btn_pdelete_clicked()
{
    // Vérifier qu’un projet est sélectionné
    QListWidgetItem* item = ui->listProjects->currentItem();
    if (!item) {
        QMessageBox::information(this, "Suppression", "Sélectionne un projet d'abord.");
        return;
    }

    // Récupérer l’ID stocké
    int id = item->data(Qt::UserRole).toInt();
    QString label = item->text();

    // Demander confirmation
    auto rep = QMessageBox::question(
        this,
        "Confirmer la suppression",
        "Supprimer ce projet ?\n\n" + label,
        QMessageBox::Yes | QMessageBox::No
    );

    if (rep != QMessageBox::Yes) return;

    
    repo->sendRequest_delete(id);
}

void GestionProjets::onLogoutTriggered()
{
    // Reset côté serveur: on ferme la session WS puis on rouvre la connexion pour l'écran d'auth
    if (m_webSocket) {
        if (m_webSocket->state() == QAbstractSocket::ConnectedState) {
            m_webSocket->close();
        }
        m_webSocket->open(QUrl("ws://127.0.0.1:9002"));
    }

    // Ré-afficher la fenêtre d'authentification (parent = AuthMenu)
    if (QWidget* p = parentWidget()) {
        p->show();
    }

    close();
}

/* apres click sur un projet, affiche le menu de renommage */
void GestionProjets::on_btn_renameProject_clicked()
{
    QListWidgetItem* item = ui->listProjects->currentItem();
    if (!item) {
        ui->btn_renameProject->hide();
        return;
    }

    int id = item->data(Qt::UserRole).toInt();
    QString oldName = item->text();
    QString newName = oldName;

    if (!askProjectText(this, "Renommer le projet", "Nouveau nom du projet :", "Entrez le nouveau nom", newName)) {
        return;
    }

    if (newName.isEmpty()) {
        QMessageBox::warning(this, "Renommage", "Le nom du projet ne peut pas être vide.");
        return;
    }

    if (newName == oldName) return;

    repo->sendRequest_rename(id, newName.toStdString());
}

void GestionProjets::showShareDialog(const QString& link)
{
    QDialog dialog(this);
    dialog.setWindowTitle("Partager le projet");
    dialog.setModal(true);
    dialog.resize(420, 140);

    QVBoxLayout* mainLayout = new QVBoxLayout(&dialog);

    QLabel* label = new QLabel("Copiez ce lien de partage :", &dialog);
    mainLayout->addWidget(label);

    QLineEdit* linkEdit = new QLineEdit(link, &dialog);
    linkEdit->setReadOnly(true);
    linkEdit->setCursorPosition(0);
    linkEdit->setSelection(0, link.length());                       // sélectionne tout directement
    linkEdit->setStyleSheet(
    "QLineEdit {"
    " padding: 6px;"
    " border: 1px solid #000000;"
    " border-radius: 6px;"
    " background: grey;"
    "}"
    );
    mainLayout->addWidget(linkEdit);

    QHBoxLayout* buttonsLayout = new QHBoxLayout();

    QPushButton* copyButton = new QPushButton("Copier", &dialog);
    QPushButton* closeButton = new QPushButton("Fermer", &dialog);

    buttonsLayout->addWidget(copyButton);
    buttonsLayout->addWidget(closeButton);

    mainLayout->addLayout(buttonsLayout);

    // connect(copyButton, &QPushButton::clicked, this, [link]() {
    //     QGuiApplication::clipboard()->setText(link);
    //     QMessageBox::information(nullptr, "Copié", "Le lien a été copié.");
    // });

    connect(closeButton, &QPushButton::clicked, &dialog, &QDialog::accept);

    dialog.exec();
}

void GestionProjets::on_btn_share_clicked()
{
    QListWidgetItem* item = ui->listProjects->currentItem();
    if (!item) return;

    int id = item->data(Qt::UserRole).toInt();

    QString code = QString("SHARE-%1-XYZ").arg(id);

    showShareDialog(code);
}



void GestionProjets::on_btn_manageMembers_clicked()
{   
    //pas besoin car bouton invisible si pas owner (Pas encore implemente)
    int projectId = selectedProjectId();
    if (projectId == -1) {
        QMessageBox::information(this, "Membres", "Sélectionne un projet d'abord.");
        return;
    }

    ProjectRole role = selectedProjectRole();
    if (!Permissions::canManagePermissions(role)) {
        QMessageBox::warning(this, "Accès refusé", "Seul le propriétaire peut gérer les membres.");
        return;
    }

    if (m_manageMembersDialog) {                        // Si une ancienne fenêtre existe déjà, on la ferme proprement
        m_manageMembersDialog->close();
        m_manageMembersDialog->deleteLater();
        m_manageMembersDialog = nullptr;
    }

    m_manageMembersDialog = new ManageMembersDialog(projectId, m_userId, this);
    m_manageMembersDialog->setAttribute(Qt::WA_DeleteOnClose);

    connect(m_manageMembersDialog, &QObject::destroyed, this, [this]() {
        m_manageMembersDialog = nullptr;
    });

    connect(m_manageMembersDialog, &ManageMembersDialog::roleChangeRequested, this, [this](int projectId, int targetUserId, ProjectRole newRole) {
        qDebug() << "Changer rôle:" << projectId << targetUserId << static_cast<int>(newRole);
        repo->sendRequest_updateMemberRole(projectId, targetUserId, newRole);
    });

    connect(m_manageMembersDialog, &ManageMembersDialog::removeMemberRequested, this, [this](int projectId, int targetUserId) {
        qDebug() << "Retirer membre:" << projectId << targetUserId;
        repo->sendRequest_removeMember(projectId, targetUserId);
    });
    m_manageMembersDialog->show();
    repo->sendRequest_projectMemberslist(projectId);
}

