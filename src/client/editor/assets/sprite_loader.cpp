
// ============================================
// Fichier : sprite_loader.cpp
// Description : Ce fichier contient la classe sprite_loader, qui servira à gérer toute la logique derrière l'importation et la gestion
// en mémoire des sprites.
// ============================================
#include "sprite_loader.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QDebug>
#include <QImageReader>
#include <QRandomGenerator>
#include <QtGlobal>

#include <algorithm>

namespace fs = std::filesystem;

namespace {

// ============================================================================
// Fonctions utilitaires locales de résolution du dossier des assets
// ============================================================================

QStringList candidate_asset_dirs()
{
//Cette liste servira à déterminer tous les endroits éligibles pour le lieu du dossier d'assets, contenu obligatoirement dans res.
//Celui-ci peut se situer dans le dossier parent, parent parent, ou parent parent parent.
    QStringList dirs;

#ifdef APP_ASSETS_DIR
    // Chemin éventuellement injecté à la compilation.
    dirs << QString::fromUtf8(APP_ASSETS_DIR);
#endif

    // Propose plusieurs chemins relatifs au binaire pour couvrir les modes
    // d'exécution fréquents (build local, lancement depuis un IDE, etc.).
    const QString appDir = QCoreApplication::applicationDirPath();
    dirs << QDir(appDir).absoluteFilePath("../../res/assets");
    dirs << QDir(appDir).absoluteFilePath("../../../res/assets");
    dirs << QDir(appDir).absoluteFilePath("../res/assets");
    dirs.removeDuplicates();
    return dirs;
}

QString resolve_assets_dir()
{
    // Retourne le premier dossier d'assets existant parmi les candidats.
    for (const QString& dir : candidate_asset_dirs()) {
        QFileInfo info(dir);
        if (info.exists() && info.isDir()) {
            return info.absoluteFilePath();
        }
    }
    return QString();
}

}

// ============================================================================
// Construction du chargeur de sprites
// ============================================================================

sprite_loader::sprite_loader()
{
//Constructeur de base de la classe.
    // Localise le dossier contenant les sprites par défaut.
    const QString assetsDir = resolve_assets_dir();
    if (assetsDir.isEmpty()) {
        qWarning() << "Impossible de trouver le dossier des sprites (res/assets).";
        return;
    }

    // Charge automatiquement tous les sprites PNG présents dans ce dossier.
    const std::vector<std::string> paths = retrieve_from_path(assetsDir.toStdString());
    for (const std::string& path : paths) {
        load_from_path(QString::fromStdString(path));
    }
}

// ============================================================================
// Ajout de sprites personnalisés via une boîte de dialogue
// ============================================================================

bool sprite_loader::addSprite(QWidget* parent)
{
//Cette fonction sert à ajouter un sprite depuis une fenêtre contextuelle.
//Ce sprite est ensuite enregistré dans le dossier d'assets, pour utilisation future.
//Paramètres : Widget Parent
//Retourne : Un bool indiquant le succès ou échec de l'opération.
    QFileDialog find_files(parent);
    find_files.setWindowTitle("Choisissez le(s) sprite(s) à ajouter");
    find_files.setFileMode(QFileDialog::ExistingFiles);
    find_files.setNameFilter("Images PNG (*.png)");
    find_files.setOption(QFileDialog::DontUseNativeDialog, true);
    find_files.setStyleSheet(QString());

    // Ouvre le sélecteur directement dans le dossier des assets s'il a été trouvé.
    const QString assetsDir = resolve_assets_dir();
    if (!assetsDir.isEmpty()) {
        find_files.setDirectory(assetsDir);
    }

    // L'utilisateur a fermé la boîte de dialogue ou annulé l'opération.
    if (find_files.exec() != QDialog::Accepted) {
        return false;
    }

    bool addedAny = false;
    const QStringList files = find_files.selectedFiles();
    for (const QString& file : files) {
        if (file.isEmpty()) {
            continue;
        }

        // Vérifie que le fichier sélectionné peut réellement être lu comme image.
        QImageReader reader(file);
        reader.setAutoTransform(true);
        if (!reader.canRead()) {
            qWarning() << "Le fichier sélectionné n'est pas une image lisible :" << file;
            continue;
        }

        QString loadPath = file;
        if (!assetsDir.isEmpty()) {
            // Copie le sprite dans le dossier des assets avant chargement afin de
            // le rendre disponible pour les prochaines ouvertures du projet.
            const QString copiedPath = copyTo(file, assetsDir);
            if (!copiedPath.isEmpty()) {
                loadPath = copiedPath;
            }
        }

        // Conserve true si au moins un sprite a été ajouté avec succès.
        addedAny = load_from_path(loadPath) || addedAny;
    }

    return addedAny;
}

bool sprite_loader::addSpriteImage(const QImage& image)
{
//Cette fonction sert à ajouter une image (QImage) au vecteur de sprites interne chargé lors de l'exécution du programme.
//Paramètre : QImage image : l'image à ajouter au vecteur
//Retourne : boolean, indiquant si un échec de l'ajout a eu lieu.
    if (image.isNull()) { //si pas d'image
        return false;
    }

    if (containsSprite(image)) { //vérifie si le sprite est déjà présent dans la liste
        return false;
    }

    sprites_loaded.append(image);
    return true;
}

bool sprite_loader::containsSprite(const QImage& image) const
{
//Cette fonction vérifie si la QImage donnée est déjà contenue dans la liste de sprites.
//Paramètres : QImage dont il faut vérifier l'appartenance à notre vecteur.
//Retourne : Bool, true si l'image est présente, false sinon.
    if (image.isNull()) {
        return false;
    }

    for (const QImage& existing : sprites_loaded) {
        if (existing.size() != image.size() || existing.format() != image.format()) {
            continue;
        }

        if (existing == image) {
            return true;
        }
    }

    return false;
}

// ============================================================================
// Gestion de la sélection des sprites
// ============================================================================

const QImage sprite_loader::select_sprite(int new_sprite_id)
{
//Cette fonction est appelée lorsqu'une sélection de nouveau sprite a lieu dans la liste de vecteur.
//Paramètres : int new_sprite_id : l'ID du nouveau sprite à choisir.
//Retourne : QImage : l'image sélectionnée par l'ID.
    // En mode sélection simple, remplace toute sélection existante.
    if (new_sprite_id >= 0 && new_sprite_id < sprites_loaded.size()) {
        selected_indices = { new_sprite_id };
    } else {
        selected_indices.clear();
    }

    return get_selectedSprite();
}

bool sprite_loader::toggle_sprite_selection(int sprite_id)
{
//Cette fonction sert à "toggle" la sélection, l'annulant si elle est présente, la mettant sinon.
//Paramètre : int sprite_id : l'ID du sprite à toggle.
//Retourne : bool, false si échec.
    // Ignore les identifiants hors bornes.
    if (sprite_id < 0 || sprite_id >= sprites_loaded.size()) {
        return false;
    }

    const int existingIndex = selected_indices.indexOf(sprite_id);
    if (existingIndex >= 0) {
        // Le sprite était déjà sélectionné : on le retire.
        selected_indices.removeAt(existingIndex);
        return false;
    }

    // Le sprite n'était pas encore sélectionné : on l'ajoute.
    selected_indices.append(sprite_id);
    return true;
}

void sprite_loader::setSelectedSprites(const QVector<int>& indices)
{
//Cette fonction sert à rajouter un ensemble d'éléments à notre vecteur contenant les sprites sélectionnés.
//Paramètre: const QVector<int>& indices : le vecteur contenant tous les ID des sprites.
//Retourne : rien.
    // Reconstruit entièrement la sélection à partir de la liste fournie.
    selected_indices.clear();

    for (int index : indices) {
        if (index < 0 || index >= sprites_loaded.size()) {
            continue;
        }
        if (!selected_indices.contains(index)) {
            selected_indices.append(index);
        }
    }
}

void sprite_loader::clear_selection()
{
    selected_indices.clear();
}

const QImage sprite_loader::get_selectedSprite() const
{
//Cette fonction retourne le sprite sélectionné. Le sprite sélectionné unairement est le dernier de la liste des indices (le dernier).
//Paramètre : rien.
//Retourne : Const QImage : l'image du sprite sélectionné.
    if (sprites_loaded.isEmpty()) {
        return QImage();
    }

    // Par convention, le sprite "actif" correspond au dernier sprite sélectionné.
    const int selectedIndex = getSelectedIndex();
    if (selectedIndex >= 0 && selectedIndex < sprites_loaded.size()) {
        return sprites_loaded[selectedIndex];
    }

    return QImage();
}

QImage sprite_loader::getSprite(int index) const
{
    if (index < 0 || index >= sprites_loaded.size()) {
        return QImage();
    }

    return sprites_loaded[index];
}

const QVector<QImage>& sprite_loader::getSprites() const
{
    return sprites_loaded;
}

int sprite_loader::getSelectedIndex() const
{
    if (selected_indices.isEmpty()) {
        return -1;
    }

    // Le dernier élément représente le sprite actuellement actif.
    return selected_indices.last();
}

int sprite_loader::getRandomSelectedIndex() const
{
    if (selected_indices.isEmpty()) {
        return -1;
    }

    // Choisit uniformément un sprite parmi tous ceux sélectionnés.
    const int randomPos = QRandomGenerator::global()->bounded(selected_indices.size());
    return selected_indices.at(randomPos);
}

bool sprite_loader::isSelected(int sprite_id) const
{
    return selected_indices.contains(sprite_id);
}

// ============================================================================
// Chargement des fichiers de sprites
// ============================================================================

std::vector<std::string> sprite_loader::retrieve_from_path(const std::string& path) const
{
//Cette fonction sert à récupérer une liste contenant les noms des fichiers dans un dossier.
//Paramètres : const std::string& path: voie vers le dossier en absolu.
//Retourne : std::vector<std::string> : vecteur de string contenant les voies absolues.
    std::vector<std::string> liste_fichiers;

    // Parcourt uniquement les fichiers réguliers du dossier donné.
    if (fs::exists(path) && fs::is_directory(path)) {
        for (const auto& entry : fs::directory_iterator(path)) {
            if (!entry.is_regular_file()) {
                continue;
            }
            liste_fichiers.push_back(entry.path().string());
        }
    }

    // Trie les chemins pour obtenir un ordre de chargement déterministe.
    std::sort(liste_fichiers.begin(), liste_fichiers.end());
    return liste_fichiers;
}

bool sprite_loader::load_from_path(const QString& pathQ)
{
//Cette fonction sert à charger une image en mémoire depuis un chemin d'accès.
//Paramètres : QString& pathQ : chemin d'accès à l'image
//Retourne : bool, false si échec.
    // Ce chargeur ne prend en charge que les fichiers PNG.
    if (!pathQ.endsWith(".png", Qt::CaseInsensitive)) {
        return false;
    }

    QImage image;
    if (!image.load(pathQ) || image.isNull()) {
        qWarning() << "Échec du chargement du sprite :" << pathQ;
        return false;
    }

    sprites_loaded.append(image);
    return true;
}

QString sprite_loader::copyTo(const QString& source, const QString& destination_folder)
{
//Cette fonction sert à copier un fichier depuis sa source à un dossier cible.
//Paramètres : Const QString& source : chemin vers le fichier à copier (source).
//             const QSTring& destination_folder : chemin vers le dossier où copier l'image.
//Retourne : QString : le chemin vers le nouveau fichier créé.
    QDir destinationDir(destination_folder);
    if (!destinationDir.exists() && !QDir().mkpath(destination_folder)) {
        qWarning() << "Impossible de créer le dossier de destination des sprites :" << destination_folder;
        return QString();
    }

    const QFileInfo sourceInfo(source);
    if (!sourceInfo.exists() || !sourceInfo.isFile()) {
        qWarning() << "Fichier sprite introuvable :" << source;
        return QString();
    }

    QString destinationPath = destinationDir.filePath(sourceInfo.fileName());

    const QString sourceCanonical = sourceInfo.canonicalFilePath();
    const QString destinationCanonical = QFileInfo(destinationPath).canonicalFilePath();
    if (!sourceCanonical.isEmpty() && !destinationCanonical.isEmpty() && sourceCanonical == destinationCanonical) {
        // Le fichier est déjà exactement celui du dossier cible.
        return destinationPath;
    }

    if (QFileInfo::exists(destinationPath)) {
        const QString baseName = sourceInfo.completeBaseName();
        const QString suffix = sourceInfo.suffix();
        int duplicateIndex = 1;

        // Génère un nom alternatif si un sprite du même nom existe déjà.
        do {
            const QString candidateName = suffix.isEmpty()
                ? QStringLiteral("%1_%2").arg(baseName).arg(duplicateIndex)
                : QStringLiteral("%1_%2.%3").arg(baseName).arg(duplicateIndex).arg(suffix);
            destinationPath = destinationDir.filePath(candidateName);
            ++duplicateIndex;
        } while (QFileInfo::exists(destinationPath));
    }

    if (!QFile::copy(source, destinationPath)) {
        qWarning() << "Impossible de copier le sprite vers" << destinationPath;
        return QString();
    }

    return destinationPath;
}

// ============================================================================
// Gestion de l'espacement entre objets placés automatiquement
// ============================================================================

float sprite_loader::getEspacement() const
{
    return espacement_objets;
}

void sprite_loader::setEspacement(int pourcentage)
{
    // Convertit un pourcentage entier en facteur multiplicatif.
    espacement_objets = static_cast<float>(pourcentage) / 100.0f;

    // Empêche un espacement trop faible, qui provoquerait des superpositions
    // excessives entre objets.
    if (espacement_objets < 0.05f) {
        espacement_objets = 0.05f;
    }
}
