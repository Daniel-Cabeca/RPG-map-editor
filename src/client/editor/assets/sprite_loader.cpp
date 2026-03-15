
// ============================================
// Fichier : sprite_loader.cpp
// Description : Gère tout les chargement de sprites, avec des méthodes pour en rajouter dynamiquement.
// ============================================


#include "sprite_loader.h"

namespace fs = std::filesystem;
static std::string calculate_dir(std::filesystem::path app_dir) {
    // parent_path() remonte d'un dossier
    return (app_dir.parent_path() / "res" / "assets").string();
}

const std::string default_dir = calculate_dir(fs::path(APP_RES_DIR)); //on obtient l'endroit où est stocké assets
//par défaut, il est dans le parent de l'application et dans un dossier nommé res

sprite_loader::sprite_loader() {
    std::vector<std::string> paths = retrieve_from_path(default_dir);

    for (const std::string& path : paths) {
        load_from_path(path);
    }

}

void sprite_loader::addSprite()
{
    //Ajoute un sprite à la liste des sprites et l'ajoute aux assets pour futures utilisations
    //Paramètres : Aucun
    //Retourne : Aucun
    QFileDialog find_files(nullptr);
    find_files.setWindowTitle("Choississez le(s) sprites à ajouter");

    QString QDefaultDir = QString::fromStdString(default_dir); // just a Qstring Conversion
    if (find_files.exec()) {
        const QStringList files = find_files.selectedFiles();
        for (const QString& file : files) {
            copyTo(file,QDefaultDir);
            load_from_path(file.toUtf8().toStdString());
        }
    }

}

const QImage sprite_loader::select_sprite(int new_sprite_id)
{
    //Change l'index du sprite sélectionné. Doit être entre 0 et la taille des sprites load
    //Paramètres : int du nouveau index sprite
    //Retourne : Sprite sélectionné (QImage)
    if (new_sprite_id >= 0 && new_sprite_id < sprites_loaded.size()) {
        selected_index = new_sprite_id;
    }
    return this->get_selectedSprite();
}

const QImage sprite_loader::get_selectedSprite()
{
    //Look-up l'image pointée par l'index
    //Paramètres : Aucun
    //Retourne : Sprite sélectionné (QImage)
    if (selected_index != -1) {
        return sprites_loaded[selected_index];
    }
    return sprites_loaded[0];
}

std::vector<std::string> sprite_loader::retrieve_from_path(std::string path) {
    //Récupère tous les fichiers dans un dossier donné
    //Paramètres : path (string)
    //Retourne : Une liste de string avec le chemin vers chaque fichier

    std::vector<std::string> liste_fichiers;

    if (fs::exists(path) && fs::is_directory(path)) {
        for (const auto& entry : fs::directory_iterator(path)) {
            fs::path file_path = entry.path();
            std::string path_string = file_path.string();
            liste_fichiers.push_back(path_string);
        }
    }
    return liste_fichiers;
}

void sprite_loader::load_from_path(std::string path) {
    //Rajoute une image (png) aux sprites disponibles
    //Paramètres : path (string)
    //Retourne rien, cependant ajoute la QImage au vecteur attribut sprites_loaded

    QString pathQ = QString::fromStdString(path);

    if (!(pathQ.endsWith(".png"))) { //only accepted format
        return;
    }

    QImage image;

    image.load(pathQ);

    this -> sprites_loaded.append(image);
}

void sprite_loader::copyTo(const QString &source, const QString &destination_folder) {
    //Copie un fichier dans un dossier de destination. Format disk/dir/folder
    //Paramètres : le fichier à copier (QString), le dossier de destination (QString)
    //Retourne rien
    QStringList path = source.split("/");
    QString only_name = path.last(); //get only the name of the file
    QString destination_check = destination_folder + "/" + only_name; //name of the destination
    if (QFile::exists(destination_check)) { //if file already exists
        QFile::remove(destination_check); //remove it
    }

    QFile::copy(source, destination_check);
}

float sprite_loader::getEspacement() const {
    return espacement_objets;
}

void sprite_loader::setEspacement(int pourcentage) {
    espacement_objets = static_cast<float>(pourcentage) / 100.0f;

    //pour éviter un espacement de 0
    if (espacement_objets < 0.05f) {
        espacement_objets = 0.05f;
    }
}
