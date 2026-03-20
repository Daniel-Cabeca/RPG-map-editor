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
#include <QComboBox>
#include <QSpinBox>
#include <QRadioButton>
#include <QFrame>
#include <QRegularExpression>
#include <QDebug>
#include <QtGlobal>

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

        QLineEdit, QDoubleSpinBox, QSpinBox, QComboBox {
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

        QLineEdit:focus, QDoubleSpinBox:focus, QSpinBox:focus, QComboBox:focus {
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

        QRadioButton {
            color: #f2f4f8;
            spacing: 8px;
            font-family: "Segoe UI";
            font-size: 13px;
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

struct ProjectCreationData {
    int sizeValueWidth = 1500;
    int sizeValueHeight = 1500;
    bool sizeInMeters = false;
    int scaleMeters = 1;
    int scalePixels = 1;

    int widthPixels() const {
        if (!sizeInMeters) return sizeValueWidth;
        return qMax(1, qRound(static_cast<double>(sizeValueWidth) * scalePixels / qMax(1, scaleMeters)));
    }

    int heightPixels() const {
        if (!sizeInMeters) return sizeValueHeight;
        return qMax(1, qRound(static_cast<double>(sizeValueHeight) * scalePixels / qMax(1, scaleMeters)));
    }
};

bool askProjectCreationData(QWidget* parent, ProjectCreationData& value)
{
    QDialog dialog(parent);
    dialog.setWindowTitle("Créer un projet");
    applyDialogTheme(dialog);

    auto* layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(18, 18, 18, 18);
    layout->setSpacing(10);

    auto* sizeLabel = new QLabel("Dimensions de la carte :", &dialog);
    layout->addWidget(sizeLabel);

    auto* unitCombo = new QComboBox(&dialog);
    unitCombo->addItem("Pixels", false);
    unitCombo->addItem("Mètres", true);
    unitCombo->setCurrentIndex(value.sizeInMeters ? 1 : 0);
    layout->addWidget(unitCombo);

    auto* sizeRow = new QHBoxLayout();
    auto* widthSpin = new QSpinBox(&dialog);
    auto* heightSpin = new QSpinBox(&dialog);
    widthSpin->setRange(1, 100000);
    heightSpin->setRange(1, 100000);
    widthSpin->setValue(value.sizeValueWidth);
    heightSpin->setValue(value.sizeValueHeight);
    widthSpin->setSuffix(value.sizeInMeters ? " m" : " px");
    heightSpin->setSuffix(value.sizeInMeters ? " m" : " px");
    sizeRow->addWidget(new QLabel("Largeur :", &dialog));
    sizeRow->addWidget(widthSpin);
    sizeRow->addSpacing(8);
    sizeRow->addWidget(new QLabel("Hauteur :", &dialog));
    sizeRow->addWidget(heightSpin);
    layout->addLayout(sizeRow);

    auto* scaleTitle = new QLabel("Échelle exacte (entiers) :", &dialog);
    layout->addWidget(scaleTitle);

    auto* scaleRow = new QHBoxLayout();
    auto* metersSpin = new QSpinBox(&dialog);
    auto* pixelsSpin = new QSpinBox(&dialog);
    metersSpin->setRange(1, 100000);
    pixelsSpin->setRange(1, 100000);
    metersSpin->setValue(value.scaleMeters);
    pixelsSpin->setValue(value.scalePixels);
    metersSpin->setSuffix(" m");
    pixelsSpin->setSuffix(" px");
    scaleRow->addWidget(metersSpin);
    scaleRow->addWidget(new QLabel("=", &dialog));
    scaleRow->addWidget(pixelsSpin);
    layout->addLayout(scaleRow);

    auto* infoLabel = new QLabel(&dialog);
    infoLabel->setWordWrap(true);
    layout->addWidget(infoLabel);

    auto updateInfo = [&]() {
        const bool sizeInMeters = unitCombo->currentData().toBool();
        widthSpin->setSuffix(sizeInMeters ? " m" : " px");
        heightSpin->setSuffix(sizeInMeters ? " m" : " px");

        const int wInput = widthSpin->value();
        const int hInput = heightSpin->value();
        const int scaleM = qMax(1, metersSpin->value());
        const int scalePx = qMax(1, pixelsSpin->value());
        const int widthPx = sizeInMeters ? qMax(1, qRound(static_cast<double>(wInput) * scalePx / scaleM)) : wInput;
        const int heightPx = sizeInMeters ? qMax(1, qRound(static_cast<double>(hInput) * scalePx / scaleM)) : hInput;
        const double widthMeters = static_cast<double>(widthPx) * scaleM / scalePx;
        const double heightMeters = static_cast<double>(heightPx) * scaleM / scalePx;

        infoLabel->setText(
            QString("Zone de base enregistrée : %1 × %2 px\nCorrespondance réelle : %3 × %4 m")
                .arg(widthPx)
                .arg(heightPx)
                .arg(QString::number(widthMeters, 'f', 2))
                .arg(QString::number(heightMeters, 'f', 2))
        );
    };

    QObject::connect(unitCombo, qOverload<int>(&QComboBox::currentIndexChanged), &dialog, updateInfo);
    QObject::connect(widthSpin, qOverload<int>(&QSpinBox::valueChanged), &dialog, updateInfo);
    QObject::connect(heightSpin, qOverload<int>(&QSpinBox::valueChanged), &dialog, updateInfo);
    QObject::connect(metersSpin, qOverload<int>(&QSpinBox::valueChanged), &dialog, updateInfo);
    QObject::connect(pixelsSpin, qOverload<int>(&QSpinBox::valueChanged), &dialog, updateInfo);
    updateInfo();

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

    widthSpin->setFocus();
    widthSpin->selectAll();

    if (dialog.exec() != QDialog::Accepted) {
        return false;
    }

    value.sizeInMeters = unitCombo->currentData().toBool();
    value.sizeValueWidth = widthSpin->value();
    value.sizeValueHeight = heightSpin->value();
    value.scaleMeters = metersSpin->value();
    value.scalePixels = pixelsSpin->value();
    return true;
}

QString buildShareCode(int projectId, bool editorRole)
{
    return QString("SHARE-%1-%2")
        .arg(projectId)
        .arg(editorRole ? "EDT" : "SPC");
}

bool parseShareCode(const QString& rawCode, int& projectIdOut)
{
    const QString code = rawCode.trimmed().toUpper();
    QRegularExpression rx("^SHARE-(\\d+)-(EDT|SPC|XYZ)$");
    QRegularExpressionMatch match = rx.match(code);
    if (!match.hasMatch()) {
        return false;
    }

    bool ok = false;
    const int parsedId = match.captured(1).toInt(&ok);
    if (!ok || parsedId <= 0) {
        return false;
    }

    projectIdOut = parsedId;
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

    disableProjectActions();

    connect(ui->listProjects, &QListWidget::itemSelectionChanged,
            this, &GestionProjets::onProjectSelectionChanged);


    // Action de déconnexion dans la barre de menu
    auto* logoutAction = new QAction(tr("Déconnexion"), this);                                                      
    ui->menubar->addAction(logoutAction);
    connect(logoutAction, &QAction::triggered, this, &GestionProjets::onLogoutTriggered);

    connect(repo.get(), &ProjectRepository::networkError, this,
            [this](const QString& msg) { QMessageBox::warning(this, "Erreur", msg); });

    connect(m_webSocket, &QWebSocket::textMessageReceived,
            repo.get(), &ProjectRepository::onTextMessageReceived,
            Qt::UniqueConnection);

    connect(repo.get(), &ProjectRepository::projectCreated, this,
            [this](const ProjectId&) {
                repo->sendRequest_projectlist();                                                                //refresh la liste des projets
            });

    connect(repo.get(), &ProjectRepository::projectListReceived, this,
            [this](const std::vector<ProjectMetaData>& list) {
                displayProjects(list);
            });

    connect(repo.get(), &ProjectRepository::projectDeleted, this,
            [this](bool success) {
                if (!success) {
                    QMessageBox::warning(this, "Suppression", "Suppression échouée.");
                    return;
                }

                repo->sendRequest_projectlist();
            });

    connect(repo.get(), &ProjectRepository::projectOpened, this,
            [this](int, int mapWidthPx, int mapHeightPx, int scaleMeters, int scalePixels) {
                MainWindow* mainWindow = new MainWindow(mapWidthPx, mapHeightPx, scaleMeters, scalePixels, this);
                mainWindow->setAttribute(Qt::WA_DeleteOnClose, true);
                mainWindow->setWs(m_webSocket);

                connect(mainWindow, &QObject::destroyed, this, [this]() {
                    this->show();
                });

                this->hide();
                mainWindow->show();
            });

    connect(repo.get(), &ProjectRepository::projectRenamed, this,
            [this](bool success) {
                if (!success) {
                    QMessageBox::warning(this, "Renommage", "Renommage échoué.");
                    return;
                }

                repo->sendRequest_projectlist();
                QMessageBox::information(this, "Renommage", "Projet renommé !");
            });

    // connect(ui->listProjects, &QListWidget::itemSelectionChanged, this,
    //         [this]() {
    //             const bool hasSelection = (ui->listProjects->currentItem() != nullptr);
    //             ui->btn_renameProject->setVisible(hasSelection);
    //             ui->btn_share->setVisible(hasSelection);
    //             ui->btn_manageMembers->setVisible(hasSelection);
    //         });

    connect(repo.get(), &ProjectRepository::membersListReceived, this,
            [this](const std::vector<ProjectMember>& members) {
                qDebug() << "Members list received:" << members.size();

                if (!m_manageMembersDialog) return;

                m_manageMembersDialog->setMembers(members);
                m_manageMembersDialog->show();
                m_manageMembersDialog->raise();
                m_manageMembersDialog->activateWindow();
            });

    connect(repo.get(), &ProjectRepository::memberRoleUpdated, this,
            [this](bool success) {
                if (!success) {
                    QMessageBox::warning(this, "Permissions", "Le changement de rôle a échoué.");
                    return;
                }

                QMessageBox::information(this, "Permissions", "Rôle mis à jour.");

                ProjectId projectId = selectedProjectId();
                if (projectId != -1) {
                    repo->sendRequest_projectMemberslist(projectId);
                }

                repo->sendRequest_projectlist();
            });

    connect(repo.get(), &ProjectRepository::memberRemoved, this,
            [this](bool success) {
                if (!success) {
                    QMessageBox::warning(this, "Permissions", "La suppression du membre a échoué.");
                    return;
                }

                QMessageBox::information(this, "Permissions", "Membre supprimé du projet.");

                ProjectId projectId = selectedProjectId();
                if (projectId != -1) {
                    repo->sendRequest_projectMemberslist(projectId);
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


/* Desactive les boutons de gestion de projets & cache les boutons de role
  Utilisé quand aucun projet n'est sélectionné ou après un refresh de liste.
*/
void GestionProjets::disableProjectActions()
{
    ui->btn_renameProject->setEnabled(false);
    ui->btn_pdelete->setEnabled(false);
    ui->btn_share->setEnabled(false);
    ui->btn_manageMembers->setEnabled(false);

    ui->btn_renameProject->hide();
    ui->btn_share->hide();
    ui->btn_manageMembers->hide();
}

/* affiche les boutons de gestion de projets en fonction du role */
void GestionProjets::updateButtonsFromRole(ProjectRole role)
{
    ui->btn_renameProject->setVisible(true);
    ui->btn_share->setVisible(true);
    ui->btn_manageMembers->setVisible(true);
    ui->btn_pdelete->setVisible(true);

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

    return static_cast<ProjectRole>(item->data(Qt::UserRole + 1).toInt());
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

void GestionProjets::onProjectSelectionChanged()
{
    updateUIForSelection();
}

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

    ProjectCreationData creationData;
    if (!askProjectCreationData(this, creationData)) {
        return;
    }

    repo->sendRequest_create(
        name.toStdString(),
        creationData.widthPixels(),
        creationData.heightPixels(),
        creationData.scaleMeters,
        creationData.scalePixels
    );
}

/* Affiche la liste des projets */
void GestionProjets::displayProjects(const std::vector<ProjectMetaData>& projects)
{
        /* ===== QListWidget ===== */
    if (QTableWidget* table = findProjectsTable(this)) {
        table->clear();
        table->setColumnCount(2);
        table->setHorizontalHeaderLabels({"ID", "Nom"});
        table->setRowCount(static_cast<int>(projects.size()));

        for (int row = 0; row < static_cast<int>(projects.size()); ++row) {
            const auto& p = projects[row];
            table->setItem(row, 0, new QTableWidgetItem(QString::number(p.id)));
            table->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(p.name)));
        }

        table->resizeColumnsToContents();
        table->horizontalHeader()->setStretchLastSection(true);
    }

    if (QListWidget* list = findProjectsList(this)) {
        list->clear();

        for (const auto& p : projects) {
            auto* item = new QListWidgetItem(QString::fromStdString(p.name));

            // Données cachées associées à l'item :
            // - UserRole     : id du projet
            // - UserRole + 1 : rôle de l'utilisateur sur ce projet
            
            item->setData(Qt::UserRole, p.id);
            item->setData(Qt::UserRole + 1, static_cast<int>(p.role));

            list->addItem(item);
        }
    }


disableProjectActions();
m_selectedProjectId = -1;

}

void GestionProjets::on_listProjects_itemDoubleClicked(QListWidgetItem *item)
{
    int id = item->data(Qt::UserRole).toInt();
    repo->sendRequest_join(id);
}

void GestionProjets::on_btn_pdelete_clicked()
{
    QListWidgetItem* item = ui->listProjects->currentItem();
    if (!item) {
        QMessageBox::information(this, "Suppression", "Sélectionne un projet d'abord.");
        return;
    }

    int id = item->data(Qt::UserRole).toInt();
    QString label = item->text();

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
    if (m_webSocket) {
        if (m_webSocket->state() == QAbstractSocket::ConnectedState) {
            m_webSocket->close();
        }
        m_webSocket->open(QUrl("ws://127.0.0.1:9002"));
    }

    if (QWidget* p = parentWidget()) {
        p->show();
    }

    close();
}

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

void GestionProjets::showShareDialog()
{
    QListWidgetItem* item = ui->listProjects->currentItem();
    const int selectedId = item ? item->data(Qt::UserRole).toInt() : -1;

    QDialog dialog(this);
    dialog.setWindowTitle("Share / Join project");
    applyDialogTheme(dialog);
    dialog.setFixedWidth(430);

    auto* layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(14, 14, 14, 14);
    layout->setSpacing(8);

    /* ===== Create share code ===== */
    auto* shareTitle = new QLabel("Create a share code:", &dialog);
    layout->addWidget(shareTitle);

    auto* editorRadio = new QRadioButton("Editor", &dialog);
    auto* spectatorRadio = new QRadioButton("Spectator", &dialog);
    spectatorRadio->setChecked(true);
    layout->addWidget(editorRadio);
    layout->addWidget(spectatorRadio);


    auto* generatedEdit = new QLineEdit(&dialog);
    generatedEdit->setReadOnly(true);
    generatedEdit->setPlaceholderText("Generated code will appear here");
    layout->addWidget(generatedEdit);

    auto* copyButton = new QPushButton("Copy code", &dialog);
    layout->addWidget(copyButton);

    auto* closeButton = new QPushButton("Close", &dialog);
    layout->addWidget(closeButton);

    auto updateGeneratedCode = [&]() {
        if (selectedId <= 0) {
            generatedEdit->clear();
            return;
        }
        generatedEdit->setText(buildShareCode(selectedId, editorRadio->isChecked()));
    };


   

    QObject::connect(editorRadio, &QRadioButton::toggled, &dialog, updateGeneratedCode);
    QObject::connect(spectatorRadio, &QRadioButton::toggled, &dialog, updateGeneratedCode);
    //QObject::connect(generateButton, &QPushButton::clicked, &dialog, updateGeneratedCode);

    QObject::connect(copyButton, &QPushButton::clicked, &dialog, [&]() { 
        const QString code = generatedEdit->text().trimmed();
        if (code.isEmpty()) {
            QMessageBox::warning(&dialog, "Partage", "Aucun code à copier.");
            return;
        }
        QGuiApplication::clipboard()->setText(code);
    });

    QObject::connect(closeButton, &QPushButton::clicked, &dialog, &QDialog::reject);

    updateGeneratedCode();
    dialog.exec();
}


void GestionProjets::on_btn_share_clicked()
{
    QListWidgetItem* item = ui->listProjects->currentItem();
    if (!item) {
        QMessageBox::information(this, "Partage", "Sélectionne un projet d'abord.");
        return;
    }

    int id = item->data(Qt::UserRole).toInt();
    showShareDialog();
}


void GestionProjets::on_btn_pjoin_clicked()
{

    /* ===== Join with code ===== */
    QDialog dialog(this);
    dialog.setWindowTitle("Rejoindre un projet");
    applyDialogTheme(dialog);
    dialog.setFixedWidth(430);

    auto* layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(14, 14, 14, 14);
    layout->setSpacing(8);

    auto* joinTitle = new QLabel("Join a project with a code:", &dialog);
    layout->addWidget(joinTitle);

    auto* joinEdit = new QLineEdit(&dialog);
    joinEdit->setPlaceholderText("Paste code here");
    layout->addWidget(joinEdit);

    auto* joinButton = new QPushButton("Join", &dialog);
    layout->addWidget(joinButton);

    auto* closeButton = new QPushButton("Close", &dialog);
    layout->addWidget(closeButton);

    QObject::connect(joinButton, &QPushButton::clicked, &dialog, [&]() {
        int projectId = -1;
        if (!parseShareCode(joinEdit->text(), projectId)) {
            QMessageBox::warning(&dialog, "Code invalide", "Le code doit être du type SHARE-15-EDT ou SHARE-15-SPC.");
            return;
        }

        repo->sendRequest_join(projectId);
        dialog.accept();
    });

    QObject::connect(closeButton, &QPushButton::clicked, &dialog, &QDialog::reject);

    joinEdit->setFocus();
    dialog.exec();
}


void GestionProjets::on_btn_manageMembers_clicked()
{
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

    if (m_manageMembersDialog) {
        m_manageMembersDialog->close();
        m_manageMembersDialog->deleteLater();
        m_manageMembersDialog = nullptr;
    }

    m_manageMembersDialog = new ManageMembersDialog(projectId, m_userId, this);
    m_manageMembersDialog->setAttribute(Qt::WA_DeleteOnClose);

    connect(m_manageMembersDialog, &QObject::destroyed, this, [this]() {
        m_manageMembersDialog = nullptr;
    });

    connect(m_manageMembersDialog, &ManageMembersDialog::roleChangeRequested, this,
            [this](int projectId, int targetUserId, ProjectRole newRole) {
                qDebug() << "Changer rôle:" << projectId << targetUserId << static_cast<int>(newRole);
                repo->sendRequest_updateMemberRole(projectId, targetUserId, newRole);
            });

    connect(m_manageMembersDialog, &ManageMembersDialog::removeMemberRequested, this,
            [this](int projectId, int targetUserId) {
                qDebug() << "Retirer membre:" << projectId << targetUserId;
                repo->sendRequest_removeMember(projectId, targetUserId);
            });

    m_manageMembersDialog->show();
    repo->sendRequest_projectMemberslist(projectId);
    }



