#include <iostream>
#include "gestion_projets_basiques.hpp"

#include <boost/uuid/uuid.hpp>
#include <boost/uuid/uuid_generators.hpp>
#include <boost/uuid/uuid_io.hpp>

#include <nlohmann/json.hpp>
#include <fstream>
#include <boost/filesystem.hpp>

#include <stdexcept>
#include <QJsonObject>
#include <QJsonDocument>
//std::invalid_argument    paramètres invalides
//std::runtime_error       erreur I/O, fichier, JSON
//std::logic_error         incohérence interne
// methode what()          description de l'erreur


namespace fs = boost::filesystem;

//Generateur de UUID
static ProjectId generate_uuid() {

    const auto new_id = boost::uuids::random_generator()();
    return boost::uuids::to_string(new_id);
};

void ProjectRepository::load_from_disk() {
    projects.clear();

    fs::path dir = fs::path(data_repository_path) / "projects";
    if (!fs::exists(dir) || !fs::is_directory(dir)) return;

    for (auto& entry : fs::directory_iterator(dir)) {
        if (!fs::is_regular_file(entry.path())) continue;
        if (entry.path().extension() != ".json") continue;

        try {
            std::ifstream in(entry.path().string());
            if (!in) continue;

            nlohmann::json j;
            in >> j;

            ProjectMetaData meta;
            meta.id = j.value("id", "");
            meta.name = j.value("name", "");
            meta.width = j.value("width", 0);
            meta.height = j.value("height", 0);

            if (!meta.id.empty() && meta.width > 0 && meta.height > 0) {
                projects[meta.id] = meta;
            }
        } catch (...) {
            // ignore fichier corrompu
        }
    }
}

/* Cree un nouveau projet*/
ProjectMetaData ProjectRepository::create_project(std::string name, int width, int height){


	if (width <= 0 || height <= 0) {                                                             //gestion erreur : largeur et hauteur doivent etre positives
        throw std::runtime_error("Width and height must be positive");                              
    }

    ProjectMetaData new_meta;
    new_meta.id = generate_uuid();
    new_meta.name = name;
    new_meta.width = width;
    new_meta.height = height;

    try{
    
    // assigner les données du projet               
        nlohmann::json j;
        j["id"] = new_meta.id;
        j["name"] = new_meta.name;
        j["width"] = new_meta.width;
        j["height"] = new_meta.height;

        fs::path dir = fs::path(data_repository_path) / "projects";             //data_repository_path==string, dir = repertoire            a modifier, seulement metadonnees en .json
        fs::create_directories(dir);                                           //creer ou verifie que le repertoire existe
        fs::path file_path = dir / (new_meta.id + ".json");                     // path/id.json
        std::string filename = file_path.string();

         std::ofstream out(filename);                                    //filename car ofstream sonctructeur n'accepte pas de boost::fs::path object directement

            if (!out) {
                throw std::runtime_error("Unable to open file for writing: " + file_path.string());
            }
    
    out << j.dump(2);                                                       //dump convertit en json, 2 = indentation

    projects.emplace(new_meta.id, new_meta);                                //projects = new_meta;
    
    }
    
    catch (const fs::filesystem_error& e) {
        throw std::runtime_error(std::string("Filesystem error: ") + e.what());
    }
    catch (const nlohmann::json::exception& e) {
        throw std::runtime_error(std::string("JSON error: ") + e.what());
    }

    return new_meta;


};

/* Renvoie la liste des projets */
std::vector<ProjectMetaData> ProjectRepository::list_projects() const{
    std::vector<ProjectMetaData> res;
    for(const std::pair<const ProjectId,ProjectMetaData> &p : projects){
        res.push_back(p.second);
    }
    return res;
};

/* Regarde si un projet existe */
bool ProjectRepository::exists(const ProjectId& id) const{
    return projects.find(id) != projects.end();                                 //parcours unordered_map et trouve id
};

/* Supprime un projet */
bool ProjectRepository::remove_project(const ProjectId& id) {
    auto it = projects.find(id);                                            //utilisation iterateur car modifier dans une boucle -> comportement en cpp decourage       
    if (it == projects.end()) {                                             // it = id si trouvee
        return false;
    }

    fs::path file_path = fs::path(data_repository_path) / "projects" / (id + ".json");
    if (!fs::remove(file_path)) {                                                       //supprime le fichier json
        return false;
    }

    projects.erase(it);                                                                 //supprime les metadonnees

    return true;
};

void ProjectRepository::sendRequest(const QString& name) {
    QJsonObject payload;
    payload["name"] = name;
    QJsonObject root;
    root["type"] = "req.project.create";
    root["payload"] = payload;
    root["requestId"] = 1;

    QJsonDocument doc(root);
    //m_webSocket.sendTextMessage(doc.toJson(QJsonDocument::Compact));
}

/* Ouvre un projet */
ProjectMetaData ProjectRepository::open_project(const ProjectId& id) const {
    
    if (!exists(id)) {
        throw std::invalid_argument("Project does not exist: " + id);
    }

    fs::path file_path = fs::path(data_repository_path) / "projects" / (id + ".json");                      //ouvre fichier json(metadonnees) A MODIFIER!

    try {
        std::ifstream in(file_path.string());
        if (!in) {
            throw std::runtime_error("Unable to open file: " + file_path.string());
        }

		nlohmann::json j;                                                                               // pour reconstruire l'objet a partir du json
        in >> j;
    }
    catch (const nlohmann::json::exception& e) {
        throw std::runtime_error(std::string("Invalid JSON format: ") + e.what());
    }
    catch (const fs::filesystem_error& e) {
        throw std::runtime_error(std::string("Filesystem error: ") + e.what());
    }

/*
    //reconstruire l'objet      
    ProjectMetaData new_meta;
    new_meta.id = j["id"];
    new_meta.name = j["name"];
    new_meta.width = j["width"];
    new_meta.height = j["height"];

*/

    //return j;
};

