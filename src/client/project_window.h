#ifndef PROJET_WINDOW_H
#define PROJET_WINDOW_H

#include <QMainWindow>
#include <QListWidgetItem>
#include <QWebSocket>
#include <memory>       // pour stocker std::unique_ptr
#include <vector>

#include "gestion_projets_basiques.hpp"

QT_BEGIN_NAMESPACE
namespace Ui {
class GestionProjets;
}
QT_END_NAMESPACE

class GestionProjets : public QMainWindow
{
    Q_OBJECT

public:
    // On garde la connexion active et l'ID de l'utilisateur
    explicit GestionProjets(QWebSocket* webSocket, int userId,QWidget *parent = nullptr);
    ~GestionProjets();

private slots:
    void on_btn_pcreate_clicked();

    void on_btn_plist_clicked();

    void GestionProjets::displayProjects(const std::vector<ProjectMetaData>& projects);

    void on_listProjects_itemDoubleClicked(QListWidgetItem *item);

    void on_btn_pdelete_clicked();

private:
    Ui::GestionProjets *ui;
    std::unique_ptr<ProjectRepository> repo;                        // pour utiliser les methode de ProjectRepository + unique_ptr pour eviter copie
    QWebSocket* m_webSocket;                                        // Pour communiquer avec le serveur
    int m_userId;
};

#endif
