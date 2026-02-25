#include "project_window.h"
#include "./ui_project_window.h"

#include <QInputDialog>
#include <QMessageBox>
#include <QListWidget>
#include <QListWidgetItem>
#include <QTableWidget>
#include <QHeaderView>
#include <QStandardPaths>
#include <QDir>

#include "gestion_projets_basiques.hpp"
#include "mainwindow.h"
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

GestionProjets::GestionProjets(QWebSocket* webSocket, int userId, QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::GestionProjets)
    , repo([&]{
         const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
         QDir().mkpath(base);                 // crée le dossier si besoin
         return std::make_unique<ProjectRepository>(base.toStdString());
      }())
    , m_webSocket(webSocket)
    , m_userId(userId) 
{
    ui->setupUi(this);
    refreshProjects(false);
}

GestionProjets::~GestionProjets()
{
    delete ui;
}

void GestionProjets::on_btn_pcreate_clicked()
{
    bool ok = false;

    // Nom
    QString name = QInputDialog::getText(
        this,
        "",                 
        "Nom du projet :",
        QLineEdit::Normal,
        "",
        &ok
        );
    if (!ok || name.trimmed().isEmpty()) return;

    // Width
    int width = QInputDialog::getInt(
        this,
        "",
        "Width :",
        800,
        1,
        100000,
        1,
        &ok
        );
    if (!ok) return;

    // Height
    int height = QInputDialog::getInt(
        this,
        "",
        "Height :",
        600,
        1,
        100000,
        1,
        &ok
        );
    if (!ok) return;

    try {
        repo->create_project(name.toStdString(), width, height);

        
        refreshProjects(false);                                                     // refresh automatique après création

        QMessageBox::information(this, "Projet : " + name, "Projet créé !");
    } catch (const std::exception& e) {
        QMessageBox::critical(this, "Erreur", e.what());
    }
}

void GestionProjets::refreshProjects(bool showEmptyPopup)
{
    const auto projects = repo->list_projects();

    // ===== QTableWidget =====
    if (QTableWidget* table = findProjectsTable(this)) {
        table->clear();
        table->setColumnCount(4);
        table->setHorizontalHeaderLabels({"ID", "Nom", "Width", "Height"});
        table->setRowCount(static_cast<int>(projects.size()));

        for (int row = 0; row < (int)projects.size(); ++row) {
            const auto& p = projects[row];

            table->setItem(row, 0, new QTableWidgetItem(QString::fromStdString(p.id)));
            table->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(p.name)));
            table->setItem(row, 2, new QTableWidgetItem(QString::number(p.width)));
            table->setItem(row, 3, new QTableWidgetItem(QString::number(p.height)));
        }

        table->resizeColumnsToContents();
        table->horizontalHeader()->setStretchLastSection(true);
    }

    // ===== QListWidget =====
    if (QListWidget* list = findProjectsList(this)) {
        list->clear();

        for (const auto& p : projects) {
            QString display =
                QString::fromStdString(p.name)
                + " (" + QString::number(p.width) + "x" + QString::number(p.height) + ")";

            auto* item = new QListWidgetItem(display);
            item->setData(Qt::UserRole, QString::fromStdString(p.id));
            list->addItem(item);
        }
    }

    if (showEmptyPopup && projects.empty()) {
        QMessageBox::information(this, "Liste", "Aucun projet trouvé.");
    }
}

void GestionProjets::on_btn_plist_clicked() {
    refreshProjects(true);
}

void GestionProjets::on_listProjects_itemDoubleClicked(QListWidgetItem *item)
{
    const QString id = item->data(Qt::UserRole).toString();

    try {

        // Ouvre l'éditeur puis permet de revenir au menu des projets.
        MainWindow* mainWindow = new MainWindow();
        mainWindow->setAttribute(Qt::WA_DeleteOnClose, true);

        // Revenir ici quand l'éditeur se ferme
        connect(mainWindow, &QObject::destroyed, this, [this]() {
            this->show();
        });

        this->hide();
        mainWindow->show();
    } catch (const std::exception& e) {
        QMessageBox::critical(this, "Erreur", e.what());
    }
}

void GestionProjets::on_btn_pdelete_clicked()
{
    // Vérifier qu’un projet est sélectionné
    QListWidgetItem* item = ui->listProjects->currentItem();
    if (!item) {
        QMessageBox::information(this, "Suppression", "Sélectionne un projet d'abord.");
        return;
    }

    // Récupérer l’ID stocké
    QString id = item->data(Qt::UserRole).toString();
    QString label = item->text();

    // Demander confirmation
    auto rep = QMessageBox::question(
        this,
        "Confirmer la suppression",
        "Supprimer ce projet ?\n\n" + label,
        QMessageBox::Yes | QMessageBox::No
    );

    if (rep != QMessageBox::Yes) return;

    //  Supprimer via le repo
    try {

        repo->remove_project(id.toStdString());

        // Refresh
        refreshProjects(false);

        QMessageBox::information(this, "Suppression", "Projet supprimé.");
    } catch (const std::exception& e) {
        QMessageBox::critical(this, "Erreur", e.what());
    }
}

void GestionProjets::onTextMessageReceived(QString message) {
    QJsonDocument doc = QJsonDocument::fromJson(message.toUtf8());
    if (doc.isNull() || !doc.isObject()) {
        // Message is invalid (not JSON) (debug)
        return;
    }
    QJsonObject root = doc.object();
    QString type = root["type"].toString();
    QJsonObject payload = root["payload"].toObject();
    // Successfully signed up
    if (type == "res.project.create_ok") {
        
    }

}
