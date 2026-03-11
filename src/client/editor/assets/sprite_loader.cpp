#include "sprite_loader.h"

namespace fs = std::filesystem;

static const std::string default_dir = std::string(APP_RES_DIR) + "/assets"; // default dir of assets

sprite_loader::sprite_loader() {
    std::vector<std::string> paths = retrieve_from_path(default_dir);

    for (const std::string& path : paths) {
        load_from_path(path);
    }

}

std::vector<std::string> sprite_loader::retrieve_from_path(std::string path) {
    //Récupère tous les fichiers dans un dossier donné
    //Paramètres : path (string)
    //Retourne : Une liste de string avec le chemin vers chaque fichier

    std::vector<std::string> liste_fichiers;

    for (const auto& entry : fs::directory_iterator(path)) {
        fs::path file_path = entry.path();
        std::string path_string = file_path.string();
        liste_fichiers.push_back(path_string);
    }

    return liste_fichiers;
}

void sprite_loader::load_from_path(std::string path) {
    //Rajoute une image (png) aux sprites disponibles
    //Paramètres : path (string)
    //Retourne rien, cependant ajoute la pixmap au vecteur attribut sprites_loaded

    QString pathQ = QString::fromStdString(path);

    if (!(pathQ.endsWith(".png"))) { //only accepted format
        return;
    }

    QImage image;

    image.load(pathQ);

    this -> sprites_loaded.append(image);
}


