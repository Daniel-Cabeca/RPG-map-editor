#include "project_window.h"
#include "./ui_project_window.h"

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

#include "gestion_projets_basiques.hpp"
#include "mainwindow.h"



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
    , repo(std::make_unique<ProjectRepository>(m_webSocket, this))
    , m_userId(userId) 
{
    repo->sendRequest_projectlist();                                                //refresh la liste
    ui->setupUi(this);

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
    QMessageBox::information(this, "Succès", "Projet créé !");});



    connect(repo.get(), &ProjectRepository::projectListReceived,this, [this](const std::vector<ProjectMetaData>& list){displayProjects(list);});

    connect(repo.get(), &ProjectRepository::projectDeleted,
            this, [this](bool success){

        if (!success) {
            QMessageBox::warning(this, "Suppression", "Suppression échouée.");
            return;
        }

        //Refresh depuis le serveur
        repo->sendRequest_projectlist();                                                    
        QMessageBox::information(this, "Suppression", "Projet supprimé !");
    });

    connect(repo.get(), &ProjectRepository::projectOpened,
            this, [this](int id){

        // Ouvre l'éditeur puis permet de revenir au menu des projets.

        MainWindow* mainWindow = new MainWindow(this);        //this = GestionProjets (parent)
        mainWindow->setAttribute(Qt::WA_DeleteOnClose, true);
        mainWindow->setWs(m_webSocket); //transmet le websocket actif

        // Revenir ici quand l'éditeur se ferme
        connect(mainWindow, &QObject::destroyed, this, [this]() {
            this->show();
        });

        this->hide();
        mainWindow->show();                                             //Ouvre une nouvelle fenêtre
    });

    
    connect(repo.get(), &ProjectRepository::projectRenamed,
        this, [this](bool success){
            if (!success) {
            QMessageBox::warning(this, "Renommage", "Renommage échoué.");
            return;
            }
            
            //Refresh depuis le serveur
            repo->sendRequest_projectlist();                                                    
            QMessageBox::information(this, "Renommage", "Projet renommé !");                
        }
    );

}

GestionProjets::~GestionProjets()
{
    delete ui;
}

/* apres click, envoie create request */
void GestionProjets::on_btn_pcreate_clicked()
{
    bool ok = false;

    // Nom
    QString name = QInputDialog::getText(this,"", "Nom du projet :", QLineEdit::Normal,"", &ok);
    if (!ok || name.trimmed().isEmpty()) return;

        repo->sendRequest_create(name.toStdString());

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

        for (const auto& p : projects) {
            auto* item = new QListWidgetItem(
                QString::fromStdString(p.name)
            );

            // on stocke toujours l'id caché
            item->setData(Qt::UserRole, p.id);
            list->addItem(item);
        }
    }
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

