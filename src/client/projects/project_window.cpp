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
#include <QMenu>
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
#include <QFileDialog>
#include <QFileInfo>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QSpinBox>
#include <QRadioButton>
#include <QFrame>
#include <QRegularExpression>
#include <QDebug>
#include <QPointer>
#include <QTimer>
#include <algorithm>
#include <QtGlobal>

#include "project_window.h"
#include "auth/authmenu.h"
#include "gestion_projets_basiques.hpp"
#include "editor/mainwindow.h"
#include "editor/assets/sprite_loader.h"
#include "./ui_project_window.h"
#include "projects/ui_project_window.h"
#include "projects/project_member.hpp"
#include "projects/role_dialog.hpp"
#include "projects/rpgmap_archive.h"

// ============================================================================
// Fonctions utilitaires locales (helpers d'interface)
// ============================================================================

namespace {

// Applique un thème sombre homogène aux boîtes de dialogue créées dans ce
// fichier (création, renommage, partage, rejoindre, etc.).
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

// Ouvre une petite boîte de dialogue pour demander un texte simple
// (par exemple le nom d'un projet à créer ou à renommer).
bool askProjectText(QWidget* parent, const QString& windowTitle, const QString& labelText, const QString& placeholder, QString& value){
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

// Regroupe les paramètres saisis lors de la création d'un projet.
// La taille peut être entrée directement en pixels ou en mètres, auquel cas
// elle est convertie ensuite en pixels grâce à l'échelle choisie.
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

// Ouvre la boîte de dialogue de création d'un projet et récupère :
// - les dimensions de base de la carte
// - l'unité utilisée (pixels ou mètres)
// - l'échelle exacte mètres <-> pixels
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

    // Met à jour en direct le résumé affiché en bas de la boîte de dialogue
    // afin de montrer la taille réellement enregistrée en pixels et la
    // correspondance physique en mètres.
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


} // namespace


// ============================================================================
// Remarque de conception
// ============================================================================

/* COMMENTAIRE: 
    stocker le rôle dans displayProjects() permet d’avoir un rôle différent pour chaque projet.
    En pratique, ça veut dire que ProjectMetaData (struct pour communiquer avec le serveur) devrait contenir aussi le rôle du user courant sur ce projet.
    Ensuite displayProjects() copie cette info dans le QListWidgetItem (liste de projets).
*/

// ============================================================================
// Fonctions utilitaires pour retrouver les widgets de liste/table de projets
// ============================================================================

static QTableWidget* findProjectsTable(QWidget* root)
{
    if (auto* t = root->findChild<QTableWidget*>("tableProjects")) return t;
    if (auto* t = root->findChild<QTableWidget*>("tblProjects")) return t;
    if (auto* t = root->findChild<QTableWidget*>("tableWidget")) return t;
    return nullptr;
}

// Recherche la QListWidget utilisée pour afficher les projets selon le nom
// effectivement présent dans l'interface Qt Designer.
static QListWidget* findProjectsList(QWidget* root)
{
    if (auto* l = root->findChild<QListWidget*>("listProjects")) return l;
    if (auto* l = root->findChild<QListWidget*>("lstProjects")) return l;
    return nullptr;
}


// ============================================================================
// Construction / destruction de la fenêtre de gestion des projets
// ============================================================================

// Constructeur étendu avec username
GestionProjets::GestionProjets(QWebSocket* webSocket, int userId, const QString& username, QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::GestionProjets)
    , m_webSocket(webSocket)
    , m_userId(userId)
    , m_myUsername(username)                // FIX: stockage du pseudo
    , repo(std::make_unique<ProjectRepository>(m_webSocket, userId, this))
{
    ui->setupUi(this);
    applyProjectWindowStyle();
    clearSelectedProjectDetails();

    // Au démarrage, aucun projet n'est sélectionné : on désactive donc
    // toutes les actions dépendantes d'une sélection.
    disableProjectActions();

    // Réagit à chaque changement de sélection dans la liste des projets pour
    // adapter l'interface au projet courant et au rôle de l'utilisateur.
    connect(ui->listProjects, &QListWidget::itemSelectionChanged,
            this, &GestionProjets::onProjectSelectionChanged);


    // Action de déconnexion dans la barre de menu
    auto* importAction = new QAction(tr("Importer un projet .rpgmap"), this);
    ui->menubar->addAction(importAction);
    connect(importAction, &QAction::triggered, this, &GestionProjets::onImportProjectTriggered);

    auto* logoutAction = new QAction(tr("Déconnexion"), this);
    ui->menubar->addAction(logoutAction);
    connect(logoutAction, &QAction::triggered, this, &GestionProjets::onLogoutTriggered);

    // Affiche toute erreur réseau renvoyée par le dépôt/repository.
    connect(repo.get(), &ProjectRepository::networkError, this,
            [this](const QString& msg) {
                if (m_importingArchive) {
                    m_importingArchive = false;
                    m_pendingImportProjectId = -1;
                    m_pendingImportedArchive = QJsonObject();
                    m_pendingImportedProjectName.clear();
                }
                m_pendingExportProjectId = -1;
                m_pendingExportKind = PendingExportKind::None;
                m_pendingExportFilePath.clear();
                m_pendingExportProjectName.clear();
                QMessageBox::warning(this, "Erreur", msg);
            });

    // Le repository centralise le traitement des messages réseau liés aux
    // projets. On lui transmet donc tous les messages texte du WebSocket.
    connect(m_webSocket, &QWebSocket::textMessageReceived,
            repo.get(), &ProjectRepository::onTextMessageReceived,
            Qt::UniqueConnection);

    // Après création d'un projet, on redemande la liste complète pour
    // rafraîchir l'affichage côté client.
    connect(repo.get(), &ProjectRepository::projectCreated, this,
            [this](const ProjectId& projectId) {
                repo->sendRequest_projectlist();

                if (m_importingArchive) {
                    m_pendingImportProjectId = projectId;
                    repo->sendRequest_join(projectId);
                }
            });

    // Quand la liste des projets arrive du serveur, on la réaffiche dans
    // l'interface.
    connect(repo.get(), &ProjectRepository::projectListReceived, this,
            [this](const std::vector<ProjectMetaData>& list) {
                displayProjects(list);

                if (m_openProjectId <= 0) {
                    return;
                }

                const auto stillAccessible = std::find_if(
                    list.begin(),
                    list.end(),
                    [this](const ProjectMetaData& project) {
                        return project.id == m_openProjectId;
                    }
                );

                if (stillAccessible != list.end()) {
                    return;
                }

                MainWindow* editor = m_openEditorWindow.data();
                m_openProjectId = -1;
                m_openEditorWindow = nullptr;

                if (editor) {
                    this->show();
                    editor->close();
                    QMessageBox::information(
                        this,
                        "Projet fermé",
                        "Ce projet a été supprimé ou vous n'y avez plus accès."
                    );
                }
            });

    // Nettoie aussi les dossiers de sprites si la suppression vient d'un autre client.
    // Le serveur diffuse cet événement à tous les clients connectés.
    connect(repo.get(), &ProjectRepository::projectListChanged, this,
            [](ProjectId projectId, const QString& action) {
                if (projectId > 0 && action == QStringLiteral("deleted")) {
                    sprite_loader::removeProjectSpriteFolders(QString::number(projectId));
                }
            });

    // Après suppression, on recharge la liste si l'opération a réussi.
    connect(repo.get(), &ProjectRepository::projectDeleted, this,
            [this](bool success) {
                const int deletedProjectId = m_pendingDeletedProjectId;
                m_pendingDeletedProjectId = -1;

                if (!success) {
                    QMessageBox::warning(this, "Suppression", "Suppression échouée.");
                    return;
                }

                if (deletedProjectId > 0) {
                    sprite_loader::removeProjectSpriteFolders(QString::number(deletedProjectId));
                }

                repo->sendRequest_projectlist();
            });

    // Quand un projet est ouvert avec succès, on crée la fenêtre d'édition
    // correspondante et on lui transmet l'identité de l'utilisateur courant.
    connect(repo.get(), &ProjectRepository::projectOpened, this,
            [this](ProjectId projectId,
                   ProjectRole role,
                   int mapWidthPx,
                   int mapHeightPx,
                   int scaleMeters,
                   int scalePixels,

                   const QJsonArray& history) {
                MainWindow* mainWindow = new MainWindow(projectId, role, mapWidthPx, mapHeightPx, scaleMeters, scalePixels, this);
                mainWindow->setAttribute(Qt::WA_DeleteOnClose, true);
                mainWindow->setWs(m_webSocket);
                mainWindow->setMyUserId(m_userId, m_myUsername); // FIX: initialise l'identité

                QString projectDisplayName = QStringLiteral("Projet %1").arg(projectId);
                if (m_importingArchive && projectId == m_pendingImportProjectId) {
                    projectDisplayName = m_pendingImportedProjectName;
                } else {
                    for (int i = 0; i < ui->listProjects->count(); ++i) {
                        QListWidgetItem* item = ui->listProjects->item(i);
                        if (item && item->data(Qt::UserRole).toInt() == projectId) {
                            projectDisplayName = item->text();
                            break;
                        }
                    }
                }
                mainWindow->setProjectDisplayName(projectDisplayName);
                mainWindow->loadProjectHistory(history);

                m_openProjectId = projectId;
                m_openEditorWindow = mainWindow;

                // Mise a jour du role de l'utilisateur courant en cas de changement de rôle editeur -> viewer
                connect(repo.get(), &ProjectRepository::onLiveRoleChanged_signal, mainWindow, &MainWindow::onLiveRoleChanged);

                // Si la fenêtre d'édition est fermée, on revient
                // sur la fenêtre de gestion des projets et on reset les attributs
                connect(mainWindow, &QObject::destroyed, this, [this]() {
                    m_openEditorWindow = nullptr;
                    m_openProjectId = -1;
                    this->show();
                });

                this->hide();
                mainWindow->show();
                mainWindow->raise();
                mainWindow->activateWindow();

                if (m_importingArchive && projectId == m_pendingImportProjectId) {
                    const QJsonObject archiveToApply = m_pendingImportedArchive;
                    QPointer<MainWindow> guardedMainWindow(mainWindow);

                    QTimer::singleShot(0, this, [this, guardedMainWindow, archiveToApply]() {
                        auto clearPendingImportState = [this]() {
                            m_importingArchive = false;
                            m_pendingImportProjectId = -1;
                            m_pendingImportedArchive = QJsonObject();
                            m_pendingImportedProjectName.clear();
                        };

                        if (!guardedMainWindow) {
                            clearPendingImportState();
                            return;
                        }

                        QString importError;
                        if (!guardedMainWindow->applyArchiveDocument(archiveToApply, &importError)) {
                            QMessageBox::warning(this,
                                                 QStringLiteral("Import"),
                                                 importError.isEmpty() ? QStringLiteral("Impossible d'importer le projet .rpgmap.") : importError);
                            clearPendingImportState();
                            guardedMainWindow->close();
                            this->show();
                            return;
                        }

                        clearPendingImportState();
                    });
                }
            });

    // Le serveur renvoie un snapshot lecture seule pour exporter depuis la
    // fenêtre de gestion sans rejoindre la room du projet.
    connect(repo.get(), &ProjectRepository::projectExportSnapshotReceived, this,
            [this](ProjectId projectId,
                   const QString& serverProjectName,
                   ProjectRole role,
                   int mapWidthPx,
                   int mapHeightPx,
                   int scaleMeters,
                   int scalePixels,
                   const QJsonArray& history) {
                if (projectId != m_pendingExportProjectId) {
                    return;
                }

                const QString filePath = m_pendingExportFilePath;
                const QString projectName = m_pendingExportProjectName.trimmed().isEmpty()
                    ? serverProjectName
                    : m_pendingExportProjectName;
                const PendingExportKind exportKind = m_pendingExportKind;

                m_pendingExportProjectId = -1;
                m_pendingExportKind = PendingExportKind::None;
                m_pendingExportFilePath.clear();
                m_pendingExportProjectName.clear();

                MainWindow exporter(projectId, role, mapWidthPx, mapHeightPx, scaleMeters, scalePixels, nullptr);
                exporter.setProjectDisplayName(projectName);
                exporter.loadProjectHistory(history);

                QString errorMessage;
                if (exportKind == PendingExportKind::Image) {
                    if (exporter.exportVisibleBaseImageToFile(filePath, &errorMessage)) {
                        QMessageBox::information(this, QStringLiteral("Export"), QStringLiteral("Image exportée avec succès."));
                    } else {
                        QMessageBox::warning(this,
                                             QStringLiteral("Export"),
                                             errorMessage.isEmpty() ? QStringLiteral("Impossible d'exporter l'image.") : errorMessage);
                    }
                    return;
                }

                if (exporter.exportArchiveToFile(filePath, &errorMessage)) {
                    QMessageBox::information(this, QStringLiteral("Export"), QStringLiteral("Projet exporté au format .rpgmap."));
                } else {
                    QMessageBox::warning(this,
                                         QStringLiteral("Export"),
                                         errorMessage.isEmpty() ? QStringLiteral("Impossible d'exporter le projet.") : errorMessage);
                }
            });

    // Après renommage, on recharge la liste et on notifie l'utilisateur.
    connect(repo.get(), &ProjectRepository::projectRenamed, this,
            [this](bool success) {
                if (!success) {
                    QMessageBox::warning(this, "Renommage", "Renommage échoué.");
                    return;
                }

                repo->sendRequest_projectlist();
                QMessageBox::information(this, "Renommage", "Projet renommé !");
            });
    
    //capter le signal de duplication de projet
    connect(repo.get(), &ProjectRepository::projectDuplicated, this,
            [this](bool success) {
                if (!success) {
                    QMessageBox::warning(this, "Duplication", "Duplication échoué.");
                    return;
                }
                repo->sendRequest_projectlist();
                QMessageBox::information(this, "Duplication", "Projet dupliqué !");
        });


    // Réception de la liste des membres d'un projet pour alimenter la boîte
    // de gestion des permissions.
    connect(repo.get(), &ProjectRepository::membersListReceived, this,
            [this](const std::vector<ProjectMember>& members) {
                qDebug() << "Members list received:" << members.size();

                if (!m_manageMembersDialog) return;

                bool amIStillOwner = false;

                for (const auto& member : members) {
                    if (member.userId == m_userId) {
                        amIStillOwner = (member.role == ProjectRole::Owner);
                        break;
                    }
                }

                if (!amIStillOwner) {
                    m_manageMembersDialog->close();
                    return;
                }

                m_manageMembersDialog->setMembers(members);
                m_manageMembersDialog->show();
                m_manageMembersDialog->raise();
                m_manageMembersDialog->activateWindow();
            });

    // Après modification d'un rôle, on recharge à la fois la liste des
    // membres et la liste des projets, car les droits visibles peuvent avoir
    // changé.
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

    // Même logique après suppression d'un membre du projet.
    connect(repo.get(), &ProjectRepository::memberRemoved, this,[this](bool success) {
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
    
    
    // Sécurité supplémentaire : on repart d'un état sans sélection avant de
    // demander la première liste de projets au serveur.
    disableProjectActions();
    m_selectedProjectId = -1;

    repo->sendRequest_projectlist();
    onProjectSelectionChanged();
}

GestionProjets::~GestionProjets()
{
    delete ui;
}


// ============================================================================
// Gestion de l'état des actions selon la sélection et le rôle
// ============================================================================

/* Desactive les boutons de gestion de projets & cache les boutons de role
  Utilisé quand aucun projet n'est sélectionné ou après un refresh de liste.
*/
void GestionProjets::disableProjectActions()
{
    ui->btn_renameProject->setEnabled(false);
    ui->btn_pdelete->setEnabled(false);
    ui->btn_share->setEnabled(false);
    ui->btn_manageMembers->setEnabled(false);

    ui->btn_duplicateProject->setEnabled(false);
    ui->btn_leaveProject->setEnabled(false);
    ui->btn_exportProject->setEnabled(false);

    // On garde les boutons visibles : l'utilisateur comprend mieux quelles actions existent.
    // Les actions non disponibles restent simplement grisées.
}

/* affiche les boutons de gestion de projets en fonction du role */
void GestionProjets::updateButtonsFromRole(ProjectRole role)
{
    ui->btn_renameProject->setVisible(true);
    ui->btn_share->setVisible(true);
    ui->btn_manageMembers->setVisible(true);
    ui->btn_pdelete->setVisible(true);
    ui->btn_exportProject->setVisible(true);
    ui->btn_duplicateProject->setVisible(true);
    ui->btn_leaveProject->setVisible(true);

    ui->btn_renameProject->setEnabled(Permissions::canRename(role));
    ui->btn_pdelete->setEnabled(Permissions::canDelete(role));
    ui->btn_share->setEnabled(Permissions::canShare(role));
    ui->btn_manageMembers->setEnabled(Permissions::canManagePermissions(role));
    ui->btn_leaveProject->setEnabled(Permissions::canLeaveProject(role));
    ui->btn_duplicateProject->setEnabled(Permissions::canDuplicateProject(role));
    ui->btn_exportProject->setEnabled(Permissions::canExport(role));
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

/* Vide le panneau de détails quand aucun projet n'est sélectionné. */
void GestionProjets::clearSelectedProjectDetails()
{
    ui->lblProjectNameValue->setText("-");
    ui->lblProjectRoleValue->setText("-");
    ui->lblProjectSizeValue->setText("-");
    ui->lblProjectScaleValue->setText("-");
    ui->lblSelectionHint->setText("Sélectionnez un projet pour voir ses informations. Double-cliquez pour ouvrir un projet.");
}

/* Remplit le panneau de détails avec les données cachées dans l'item sélectionné. */
void GestionProjets::updateSelectedProjectDetails()
{
    QListWidgetItem* item = ui->listProjects->currentItem();
    if (!item) {
        clearSelectedProjectDetails();
        return;
    }

    const int projectId = item->data(Qt::UserRole).toInt();
    const ProjectRole role = static_cast<ProjectRole>(item->data(Qt::UserRole + 1).toInt());
    const int widthPx = item->data(Qt::UserRole + 2).toInt();
    const int heightPx = item->data(Qt::UserRole + 3).toInt();
    const int scaleMeters = item->data(Qt::UserRole + 4).toInt();
    const int scalePixels = item->data(Qt::UserRole + 5).toInt();

    ui->lblProjectNameValue->setText(item->text());
    ui->lblProjectRoleValue->setText(roleToString(role));
    ui->lblProjectSizeValue->setText(QString("%1 × %2 px").arg(widthPx).arg(heightPx));
    ui->lblProjectScaleValue->setText(QString("%1 m = %2 px").arg(scaleMeters).arg(scalePixels));
    ui->lblSelectionHint->setText("Double-cliquez sur ce projet pour l'ouvrir.");
}

/* Style global de cette fenêtre : groupes lisibles, boutons cohérents, action dangereuse en rouge. */
void GestionProjets::applyProjectWindowStyle()
{
    setWindowTitle("RPG Map Editor - Projets");

    ui->centralwidget->setStyleSheet(R"(
        QWidget {
            background-color: #181a1f;
            color: #f2f4f8;
            font-family: "Segoe UI";
            font-size: 13px;
        }

        QGroupBox {
            border: 1px solid #3d414b;
            border-radius: 10px;
            margin-top: 12px;
            padding: 12px;
            background-color: #20232a;
            font-weight: 600;
        }

        QGroupBox::title {
            subcontrol-origin: margin;
            left: 12px;
            padding: 0 6px;
            color: #d7dbe5;
            background-color: #20232a;
        }

        QListWidget, QLineEdit {
            background-color: #23252b;
            color: #f2f4f8;
            border: 1px solid #3d414b;
            border-radius: 8px;
            padding: 6px;
            selection-background-color: #2563eb;
            selection-color: white;
        }

        QListWidget::item {
            padding: 8px;
            border-radius: 6px;
        }

        QListWidget::item:hover {
            background-color: #2d313a;
        }

        QListWidget::item:selected {
            background-color: #2563eb;
            color: white;
        }

        QLabel#lblSelectionHint {
            color: #9ca3af;
            font-style: italic;
        }

        QPushButton {
            background-color: #353840;
            color: #f2f4f8;
            border: 1px solid #444854;
            border-radius: 8px;
            padding: 7px 12px;
            min-height: 28px;
            font-weight: 500;
        }

        QPushButton:hover {
            background-color: #404552;
            border: 1px solid #4f8cff;
        }

        QPushButton:disabled {
            background-color: #252832;
            color: #777f8c;
            border: 1px solid #343844;
        }

        QPushButton#btn_pcreate, QPushButton#btn_pjoin {
            background-color: #2563eb;
            color: white;
            border: 1px solid #3b82f6;
            font-weight: 600;
        }

        QPushButton#btn_pcreate:hover, QPushButton#btn_pjoin:hover {
            background-color: #1d4ed8;
        }

        QPushButton#btn_pdelete {
            background-color: #7f1d1d;
            color: white;
            border: 1px solid #991b1b;
            font-weight: 600;
        }

        QPushButton#btn_pdelete:hover {
            background-color: #991b1b;
        }

        QPushButton#btn_pdelete:disabled {
            background-color: #302426;
            color: #8b949e;
            border: 1px solid #453034;
        }
    )");
}


/* Met a jour l'interface en fonction du projet selectionne */
void GestionProjets::updateUIForSelection()
{
    m_selectedProjectId = selectedProjectId();

    if (m_selectedProjectId == -1) {
        disableProjectActions();
        clearSelectedProjectDetails();
        return;
    }

    updateButtonsFromRole(selectedProjectRole());
    updateSelectedProjectDetails();
}

void GestionProjets::onProjectSelectionChanged()
{
    updateUIForSelection();
}

// ============================================================================
// Actions principales sur les projets
// ============================================================================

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

    // Demande ensuite les dimensions de carte et l'échelle du projet.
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
    // La fonction sait alimenter à la fois un QTableWidget et une QListWidget
    // selon le widget effectivement présent dans l'interface.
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

            /* Données cachées associées à l'item :
            // - UserRole     : id du projet
            // - UserRole + 1 : rôle de l'utilisateur sur ce projet

            chaque item affiche juste le nom du projet, mais quand l’utilisateur clique dessus, 
            l’application doit savoir quel projet réel est concerné + quel role l'utilisateur a.
            -> pour griser les boutons
            -> utiliser pour envoyer des requêtes au serveur

            */
            item->setData(Qt::UserRole, p.id);
            item->setData(Qt::UserRole + 1, static_cast<int>(p.role));
            item->setData(Qt::UserRole + 2, p.mapWidthPx);
            item->setData(Qt::UserRole + 3, p.mapHeightPx);
            item->setData(Qt::UserRole + 4, p.scaleMeters);
            item->setData(Qt::UserRole + 5, p.scalePixels);

            list->addItem(item);
        }
    }


    // Après reconstruction complète de la liste, on efface la sélection
    // courante et on repasse l'interface dans un état neutre.
    disableProjectActions();
    clearSelectedProjectDetails();
    m_selectedProjectId = -1;

}

// Un double-clic sur un projet tente de l'ouvrir/rejoindre immédiatement.
void GestionProjets::on_listProjects_itemDoubleClicked(QListWidgetItem *item)
{
    int id = item->data(Qt::UserRole).toInt();

    //si projet deja ouvert ou en cours d'ouverture
    if (id == m_openProjectId){
        if(m_openEditorWindow){
            m_openEditorWindow->raise();
            m_openEditorWindow->activateWindow();
        }
        return;
    }

    // On marque ce projet comme "en cours d'ouverture"
    m_openProjectId = id;

    repo->sendRequest_join(id);
}

// Supprime le projet actuellement sélectionné après confirmation.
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

    m_pendingDeletedProjectId = id;
    repo->sendRequest_delete(id);
}

// Ferme la session courante : la fenêtre est fermée, la fenêtre parente
// (authentification) est réaffichée et le WebSocket est rouvert proprement.
void GestionProjets::onLogoutTriggered()
{
    if (auto* authMenu = qobject_cast<AuthMenu*>(parentWidget())) {
        authMenu->reconnectToSelectedServer();
        authMenu->show();
    } else {
        // Ne jamais rouvrir ici vers 127.0.0.1 : si le client était connecté
        // à un serveur distant, cela casserait la session suivante. L'adresse
        // serveur reste la responsabilité d'AuthMenu.
        if (m_webSocket && m_webSocket->state() == QAbstractSocket::ConnectedState) {
            m_webSocket->close();
        }

        if (QWidget* p = parentWidget()) {
            p->show();
        }
    }

    close();
}

// Renomme le projet actuellement sélectionné.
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


// ============================================================================
// Partage de projet et jonction via code
// ============================================================================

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

    // Partie 1 : génération d'un code de partage pour inviter un membre
    // avec le rôle Editor ou Viewer.
    auto* shareTitle = new QLabel("Create a share code:", &dialog);
    layout->addWidget(shareTitle);

    auto* editorRadio = new QRadioButton("Editor", &dialog);
    auto* spectatorRadio = new QRadioButton("Spectator", &dialog);
    auto* generateButton = new QPushButton("Générer le code",&dialog);
    spectatorRadio->setChecked(true);
    layout->addWidget(editorRadio);
    layout->addWidget(spectatorRadio);
    layout->addWidget(generateButton);


    auto* generatedEdit = new QLineEdit(&dialog);
    generatedEdit->setReadOnly(true);
    generatedEdit->setPlaceholderText("Generated code will appear here");
    layout->addWidget(generatedEdit);

    auto* copyButton = new QPushButton("Copy code", &dialog);
    layout->addWidget(copyButton);

    auto* closeButton = new QPushButton("Close", &dialog);
    layout->addWidget(closeButton);

    /*auto updateGeneratedCode = [&]() {
        if (selectedId <= 0) {
            generatedEdit->clear();
            return;
        }
        generatedEdit->setText(buildShareCode(selectedId, editorRadio->isChecked()));       // KARAZ regarde au dessus fonction buildShareCode
    };*/


    //QObject::connect(editorRadio, &QRadioButton::toggled, &dialog, updateGeneratedCode);
    //QObject::connect(spectatorRadio, &QRadioButton::toggled, &dialog, updateGeneratedCode);
    // Demande au serveur de générer un code de partage pour le projet
    // sélectionné et le rôle choisi.
    QObject::connect(generateButton, &QPushButton::clicked, &dialog, [&]() {
        if (selectedId > 0) {
            ProjectRole roleEnum = editorRadio->isChecked() ? ProjectRole::Editor : ProjectRole::Viewer;
            // Generate the code using the enum
            repo->sendRequest_shareCode(selectedId, roleEnum);
            generatedEdit->setText("Génération en cours...");
        } else {
            generatedEdit->clear();
        }
    });

    // Copie le code généré dans le presse-papiers pour pouvoir l'envoyer
    // facilement à un autre utilisateur.
    QObject::connect(copyButton, &QPushButton::clicked, &dialog, [&]() { 
        const QString code = generatedEdit->text().trimmed();
        if (code.isEmpty()) {
            QMessageBox::warning(&dialog, "Partage", "Aucun code à copier.");
            return;
        }
        QGuiApplication::clipboard()->setText(code);
    });

    QObject::connect(closeButton, &QPushButton::clicked, &dialog, &QDialog::reject);

    // Réception asynchrone du code généré par le serveur.
    connect(repo.get(), &ProjectRepository::shareCodeGenerated, this,
            [&](const QString& code) {
                if (code.size() != 8){
                    QMessageBox::warning(this, "Erreur", "La génération de code a échouée.");
                    return;
                }
                generatedEdit->setText(code);
            });

    dialog.exec();
}


// Ouvre la boîte de dialogue de partage pour le projet sélectionné.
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

// Permet de rejoindre un projet à partir d'un code de partage reçu.
void GestionProjets::on_btn_pjoin_clicked()
{
    // Le code est maintenant saisi directement dans la page d'accueil,
    // dans le groupe "Rejoindre un projet".
    const QString code = ui->editShareCode->text().trimmed();

    if (code.isEmpty()) {
        QMessageBox::warning(this, "Rejoindre", "Veuillez entrer un code de partage.");
        ui->editShareCode->setFocus();
        return;
    }

    repo->sendRequest_joinMembers(code);
    ui->editShareCode->clear();
}



// Ouvre la fenêtre de gestion des membres et des rôles du projet courant.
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

    // S'il existe déjà une boîte de gestion ouverte, on la remplace pour
    // repartir d'un état propre.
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

    // Relaye les actions de l'interface vers les requêtes serveur.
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

void GestionProjets::onImportProjectTriggered()
{
    if (m_importingArchive) {
        QMessageBox::information(this, QStringLiteral("Import"), QStringLiteral("Un import est déjà en cours."));
        return;
    }

    const QString filePath = QFileDialog::getOpenFileName(
        this,
        QStringLiteral("Importer un projet .rpgmap"),
        QString(),
        QStringLiteral("Projet RPG Map (*.rpgmap)"));

    if (filePath.isEmpty()) {
        return;
    }

    QJsonObject archive;
    QString errorMessage;
    if (!rpgmap_archive::loadFromFile(filePath, &archive, &errorMessage)) {
        QMessageBox::warning(this, QStringLiteral("Import"), errorMessage);
        return;
    }

    rpgmap_archive::Metadata metadata;
    if (!rpgmap_archive::extractMetadata(archive, &metadata, &errorMessage)) {
        QMessageBox::warning(this, QStringLiteral("Import"), errorMessage);
        return;
    }

    QString projectName = metadata.projectName;
    if (!askProjectText(this,
                        QStringLiteral("Importer le projet"),
                        QStringLiteral("Nom du nouveau projet :"),
                        QStringLiteral("Entrez le nom du projet importé"),
                        projectName)) {
        return;
    }

    if (projectName.trimmed().isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Import"), QStringLiteral("Le nom du projet importé ne peut pas être vide."));
        return;
    }

    m_importingArchive = true;
    m_pendingImportProjectId = -1;
    m_pendingImportedArchive = archive;
    m_pendingImportedProjectName = projectName.trimmed();
    m_pendingImportedArchive[QStringLiteral("project")] = QJsonObject{
        {QStringLiteral("name"), m_pendingImportedProjectName},
        {QStringLiteral("mapWidthPx"), metadata.mapWidthPx},
        {QStringLiteral("mapHeightPx"), metadata.mapHeightPx},
        {QStringLiteral("scaleMeters"), metadata.scaleMeters},
        {QStringLiteral("scalePixels"), metadata.scalePixels},
        {QStringLiteral("metersPerPixel"), static_cast<double>(metadata.scaleMeters) / qMax(1, metadata.scalePixels)}
    };

    repo->sendRequest_create(
        m_pendingImportedProjectName.toStdString(),
        metadata.mapWidthPx,
        metadata.mapHeightPx,
        metadata.scaleMeters,
        metadata.scalePixels);
}

void GestionProjets::on_btn_leaveProject_clicked()
{
    int projectId = selectedProjectId();
    if (projectId == -1) {
        QMessageBox::information(this, "Quitter", "Sélectionne un projet d'abord.");
        return;
    }

    repo->sendRequest_leaveProject(projectId, m_userId);
}


void GestionProjets::on_btn_duplicateProject_clicked()
{
    int projectId = selectedProjectId();
    if (projectId == -1) {
        QMessageBox::information(this, "Dupliquer", "Sélectionne un projet d'abord.");
        return;
    }

    repo->sendRequest_duplicate(projectId);
}


void GestionProjets::on_btn_exportProject_clicked()
{
    const int projectId = selectedProjectId();
    if (projectId == -1) {
        QMessageBox::information(this, QStringLiteral("Export"), QStringLiteral("Sélectionne un projet d'abord."));
        return;
    }

    const ProjectRole role = selectedProjectRole();
    if (!Permissions::canExport(role)) {
        QMessageBox::warning(this, QStringLiteral("Export"), QStringLiteral("Tu n'as pas le droit d'exporter ce projet."));
        return;
    }

    QMenu exportMenu(this);
    QAction* exportImageAction = exportMenu.addAction(QStringLiteral("Exporter l'image…"));
    QAction* exportArchiveAction = exportMenu.addAction(QStringLiteral("Exporter le projet (.rpgmap)…"));
    QAction* selectedAction = exportMenu.exec(ui->btn_exportProject->mapToGlobal(QPoint(0, ui->btn_exportProject->height())));

    if (!selectedAction) {
        return;
    }

    const PendingExportKind exportKind = selectedAction == exportImageAction
        ? PendingExportKind::Image
        : PendingExportKind::Archive;
    Q_UNUSED(exportArchiveAction);

    QListWidgetItem* item = ui->listProjects->currentItem();
    const QString projectName = item ? item->text().trimmed() : QStringLiteral("Projet %1").arg(projectId);
    const QString defaultStem = projectName.isEmpty() ? QStringLiteral("project") : projectName;

    QString filePath;
    if (exportKind == PendingExportKind::Image) {
        filePath = QFileDialog::getSaveFileName(
            this,
            QStringLiteral("Exporter l'image du projet"),
            defaultStem + QStringLiteral(".png"),
            QStringLiteral("Images (*.png *.jpg *.jpeg *.bmp)"));
    } else {
        filePath = QFileDialog::getSaveFileName(
            this,
            QStringLiteral("Exporter le projet"),
            defaultStem + QStringLiteral(".rpgmap"),
            QStringLiteral("Projet RPG Map (*.rpgmap)"));
    }

    if (filePath.isEmpty()) {
        return;
    }

    QFileInfo info(filePath);
    if (info.suffix().isEmpty()) {
        filePath += exportKind == PendingExportKind::Image
            ? QStringLiteral(".png")
            : QStringLiteral(".rpgmap");
    }

    if (m_openEditorWindow && m_openProjectId == projectId) {
        QString errorMessage;
        if (exportKind == PendingExportKind::Image) {
            if (m_openEditorWindow->exportVisibleBaseImageToFile(filePath, &errorMessage)) {
                QMessageBox::information(this, QStringLiteral("Export"), QStringLiteral("Image exportée avec succès."));
            } else {
                QMessageBox::warning(this,
                                     QStringLiteral("Export"),
                                     errorMessage.isEmpty() ? QStringLiteral("Impossible d'exporter l'image.") : errorMessage);
            }
            return;
        }

        if (m_openEditorWindow->exportArchiveToFile(filePath, &errorMessage)) {
            QMessageBox::information(this, QStringLiteral("Export"), QStringLiteral("Projet exporté au format .rpgmap."));
        } else {
            QMessageBox::warning(this,
                                 QStringLiteral("Export"),
                                 errorMessage.isEmpty() ? QStringLiteral("Impossible d'exporter le projet.") : errorMessage);
        }
        return;
    }

    m_pendingExportProjectId = projectId;
    m_pendingExportKind = exportKind;
    m_pendingExportFilePath = filePath;
    m_pendingExportProjectName = projectName;
    repo->sendRequest_exportSnapshot(projectId);
}
