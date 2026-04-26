// ============================================
// Fichier : sprite_loader.cpp
// Description : Ce fichier contient la classe sprite_loader, qui servira à gérer toute la logique derrière l'importation et la gestion
// en mémoire des sprites.
// ============================================
#include "sprite_loader.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QDebug>
#include <QImageReader>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QtGlobal>

#include <algorithm>

namespace fs = std::filesystem;

namespace {

// ============================================================================
// Fonctions utilitaires locales de résolution du dossier des assets
// ============================================================================

QByteArray imageDigest(const QImage& image)
{
    if (image.isNull()) {
        return QByteArray();
    }

    const QImage normalized = image.convertToFormat(QImage::Format_RGBA8888);
    const qint32 width = normalized.width();
    const qint32 height = normalized.height();
    const QByteArray rawBytes(reinterpret_cast<const char*>(normalized.constBits()),
                              static_cast<qsizetype>(normalized.sizeInBytes()));

    QCryptographicHash hash(QCryptographicHash::Sha256);
    hash.addData(QByteArrayView(reinterpret_cast<const char*>(&width), sizeof(width)));
    hash.addData(QByteArrayView(reinterpret_cast<const char*>(&height), sizeof(height)));
    hash.addData(rawBytes);
    return hash.result().toHex();
}

QString sanitizedProjectFolderToken(const QString& projectId)
{
    QString token = projectId.trimmed();
    if (token.isEmpty()) {
        return QString();
    }

    bool ok = false;
    const qlonglong numericId = token.toLongLong(&ok);
    if (ok) {
        return QString::number(numericId);
    }

    token.replace(QRegularExpression(QStringLiteral(R"([^A-Za-z0-9_-]+)")), QStringLiteral("_"));
    token.remove(QRegularExpression(QStringLiteral(R"(^_+|_+$)")));
    return token;
}

QStringList candidate_res_dirs()
{
//Cette liste servira à déterminer tous les endroits éligibles pour le dossier res.
//Celui-ci peut se situer dans le dossier parent, parent parent, ou parent parent parent.
    QStringList dirs;

#ifdef APP_ASSETS_DIR
    QDir configuredAssets(QString::fromUtf8(APP_ASSETS_DIR));
    if (configuredAssets.exists()) {
        configuredAssets.cdUp();
        dirs << configuredAssets.absolutePath();
    }
#endif

    // Propose plusieurs chemins relatifs au binaire pour couvrir les modes
    // d'exécution fréquents (build local, lancement depuis un IDE, etc.).
    const QString appDir = QCoreApplication::applicationDirPath();
    dirs << QDir(appDir).absoluteFilePath("../../res");
    dirs << QDir(appDir).absoluteFilePath("../../../res");
    dirs << QDir(appDir).absoluteFilePath("../res");
    dirs.removeDuplicates();
    return dirs;
}

QString resolve_res_root(bool requireExisting)
{
    const QStringList candidates = candidate_res_dirs();
    for (const QString& dir : candidates) {
        QFileInfo info(dir);
        if (info.exists() && info.isDir()) {
            return info.absoluteFilePath();
        }
    }

    if (!requireExisting && !candidates.isEmpty()) {
        return QDir(candidates.first()).absolutePath();
    }

    return QString();
}

}

// ============================================================================
// Construction du chargeur de sprites
// ============================================================================

sprite_loader::sprite_loader(const QString& projectId)
    : m_projectId(projectId.trimmed())
{
//Constructeur de base de la classe.
    // Localise le dossier contenant les sprites par défaut.
    const QString assetsDir = resolveSharedAssetsDir();
    if (assetsDir.isEmpty()) {
        qWarning() << "Impossible de trouver le dossier des sprites (res/assets).";
    } else {
        // Charge automatiquement tous les sprites PNG présents dans ce dossier.
        const std::vector<std::string> sharedPaths = retrieve_from_path(assetsDir.toStdString());
        for (const std::string& path : sharedPaths) {
            load_from_path(QString::fromStdString(path));
        }
    }

    QStringList projectDirs;
    const QString canonicalProjectDir = resolveProjectAssetsDir();
    if (!canonicalProjectDir.isEmpty()) {
        projectDirs << canonicalProjectDir;
    }

    const QString legacyProjectDir = resolveLegacyProjectAssetsDir();
    if (!legacyProjectDir.isEmpty()) {
        projectDirs << legacyProjectDir;
    }

    projectDirs.removeDuplicates();
    for (const QString& projectDir : projectDirs) {
        const std::vector<std::string> projectPaths = retrieve_from_path(projectDir.toStdString());
        for (const std::string& path : projectPaths) {
            load_from_path(QString::fromStdString(path), true);
        }
    }
}

QString sprite_loader::resolveSharedAssetsDir() const
{
    const QString resRoot = resolve_res_root(true);
    if (resRoot.isEmpty()) {
        return QString();
    }

    const QString assetsDir = QDir(resRoot).filePath(QStringLiteral("assets"));
    QFileInfo info(assetsDir);
    if (info.exists() && info.isDir()) {
        return info.absoluteFilePath();
    }

    return QString();
}

QString sprite_loader::projectFolderName() const
{
    const QString token = sanitizedProjectFolderToken(m_projectId);
    if (token.isEmpty()) {
        return QString();
    }

    return QStringLiteral("project_%1").arg(token);
}

QString sprite_loader::resolveProjectAssetsDir() const
{
    const QString folderName = projectFolderName();
    if (folderName.isEmpty()) {
        return QString();
    }

    const QString resRoot = resolve_res_root(true);
    if (resRoot.isEmpty()) {
        return QString();
    }

    const QString projectDir = QDir(resRoot).filePath(folderName);
    QFileInfo info(projectDir);
    if (info.exists() && info.isDir()) {
        return info.absoluteFilePath();
    }

    return QString();
}

QString sprite_loader::resolveLegacyProjectAssetsDir() const
{
    if (m_projectId.isEmpty()) {
        return QString();
    }

    const QString resRoot = resolve_res_root(true);
    if (resRoot.isEmpty()) {
        return QString();
    }

    const QString legacyDir = QDir(resRoot).filePath(m_projectId);
    QFileInfo info(legacyDir);
    if (info.exists() && info.isDir()) {
        return info.absoluteFilePath();
    }

    return QString();
}

QString sprite_loader::resolveImportDestinationDir() const
{
    QString destinationDir;

    const QString folderName = projectFolderName();
    if (!folderName.isEmpty()) {
        const QString resRoot = resolve_res_root(false);
        if (!resRoot.isEmpty()) {
            destinationDir = QDir(resRoot).filePath(folderName);
        }
    }

    if (destinationDir.isEmpty()) {
        destinationDir = resolveSharedAssetsDir();
    }

    return destinationDir;
}

bool sprite_loader::removeProjectSpriteFolders(const QString& projectId)
{
    const QString token = sanitizedProjectFolderToken(projectId);
    if (token.isEmpty()) {
        return false;
    }

    const QString resRoot = resolve_res_root(true);
    if (resRoot.isEmpty()) {
        return false;
    }

    const QFileInfo resRootInfo(resRoot);
    const QString canonicalResRoot = resRootInfo.canonicalFilePath();
    if (canonicalResRoot.isEmpty()) {
        return false;
    }

    QDir resDir(canonicalResRoot);
    const QStringList folderNames = {
        QStringLiteral("project_%1").arg(token),
        token
    };

    bool ok = true;

    for (const QString& folderName : folderNames) {
        if (folderName.isEmpty() || folderName == QStringLiteral("assets")) {
            continue;
        }

        const QString folderPath = resDir.filePath(folderName);
        const QFileInfo folderInfo(folderPath);
        if (!folderInfo.exists()) {
            continue;
        }

        // Sécurité importante : on ne supprime que des dossiers directs de res.
        // On ignore les liens symboliques et tout chemin qui sortirait de res.
        if (!folderInfo.isDir() || folderInfo.isSymLink()) {
            qWarning() << "Dossier de sprites du projet ignoré car invalide :" << folderPath;
            ok = false;
            continue;
        }

        const QString canonicalFolder = folderInfo.canonicalFilePath();
        if (canonicalFolder.isEmpty()
            || !canonicalFolder.startsWith(canonicalResRoot + QDir::separator())
            || QFileInfo(canonicalFolder).absolutePath() != canonicalResRoot
            || QFileInfo(canonicalFolder).fileName() == QStringLiteral("assets")) {
            qWarning() << "Dossier de sprites du projet ignoré car hors de res :" << folderPath;
            ok = false;
            continue;
        }

        QDir projectDir(folderPath);
        if (!projectDir.removeRecursively()) {
            qWarning() << "Impossible de supprimer le dossier de sprites du projet :" << folderPath;
            ok = false;
        }
    }

    return ok;
}

QString sprite_loader::persistSpriteImage(const QImage& image) const
{
    if (image.isNull() || m_projectId.isEmpty()) {
        return QString();
    }

    const QString destinationDir = resolveImportDestinationDir();
    if (destinationDir.isEmpty()) {
        return QString();
    }

    QDir dir(destinationDir);
    if (!dir.exists() && !QDir().mkpath(destinationDir)) {
        qWarning() << "Impossible de créer le dossier de sprites du projet :" << destinationDir;
        return QString();
    }

    QByteArray pngBytes;
    QBuffer buffer(&pngBytes);
    buffer.open(QIODevice::WriteOnly);
    if (!image.save(&buffer, "PNG")) {
        qWarning() << "Impossible de sérialiser le sprite en PNG pour le projet" << m_projectId;
        return QString();
    }

    const QByteArray digest = imageDigest(image);
    const QString existingPath = findExistingSpriteByDigest(destinationDir, digest);
    if (!existingPath.isEmpty()) {
        return existingPath;
    }

    const QString fileName = QStringLiteral("sprite_%1.png").arg(QString::fromLatin1(digest.left(24)));
    const QString destinationPath = dir.filePath(fileName);

    if (QFileInfo::exists(destinationPath)) {
        return destinationPath;
    }

    QFile outFile(destinationPath);
    if (!outFile.open(QIODevice::WriteOnly)) {
        qWarning() << "Impossible d'ouvrir le fichier sprite du projet :" << destinationPath;
        return QString();
    }

    if (outFile.write(pngBytes) != pngBytes.size()) {
        qWarning() << "Impossible d'écrire complètement le sprite du projet :" << destinationPath;
        outFile.close();
        QFile::remove(destinationPath);
        return QString();
    }

    outFile.close();
    return destinationPath;
}

QString sprite_loader::findExistingSpriteByDigest(const QString& folderPath, const QByteArray& digest) const
{
    if (folderPath.isEmpty() || digest.isEmpty()) {
        return QString();
    }

    const std::vector<std::string> files = retrieve_from_path(folderPath.toStdString());
    for (const std::string& filePath : files) {
        const QString candidatePath = QString::fromStdString(filePath);
        if (!candidatePath.endsWith(QStringLiteral(".png"), Qt::CaseInsensitive)) {
            continue;
        }

        QImage candidateImage;
        if (!candidateImage.load(candidatePath) || candidateImage.isNull()) {
            continue;
        }

        if (imageDigest(candidateImage) == digest) {
            return candidatePath;
        }
    }

    return QString();
}

// ============================================================================
// Ajout de sprites personnalisés via une boîte de dialogue
// ============================================================================

bool sprite_loader::addSprite(QWidget* parent, QVector<QImage>* importedSprites)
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

    // Ouvre le sélecteur directement dans le dossier des sprites du projet si possible,
    // sinon dans la bibliothèque partagée.
    const QString preferredDir = !resolveProjectAssetsDir().isEmpty()
        ? resolveProjectAssetsDir()
        : resolveSharedAssetsDir();
    if (!preferredDir.isEmpty()) {
        find_files.setDirectory(preferredDir);
    }

    // L'utilisateur a fermé la boîte de dialogue ou annulé l'opération.
    if (find_files.exec() != QDialog::Accepted) {
        return false;
    }

    bool addedAny = false;
    const QString destinationDir = resolveImportDestinationDir();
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

        const QImage spriteImage = reader.read();
        if (spriteImage.isNull()) {
            qWarning() << "Impossible de décoder le sprite sélectionné :" << file;
            continue;
        }

        if (!addSpriteImage(spriteImage)) {
            continue;
        }

        if (!destinationDir.isEmpty()) {
            copyTo(file, destinationDir);
        }

        if (importedSprites) {
            importedSprites->append(spriteImage);
        }

        // Conserve true si au moins un sprite a été ajouté avec succès.
        addedAny = true;
    }

    return addedAny;
}

bool sprite_loader::addSpriteImage(const QImage& image, bool persistToProjectFolder)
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

    if (persistToProjectFolder) {
        persistSpriteImage(image);
    }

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

    const QByteArray targetDigest = imageDigest(image);
    if (targetDigest.isEmpty()) {
        return false;
    }

    for (const QImage& existing : sprites_loaded) {
        if (imageDigest(existing) == targetDigest) {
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

bool sprite_loader::load_from_path(const QString& pathQ, bool deduplicate)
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

    if (deduplicate) {
        return addSpriteImage(image);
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

    QImage sourceImage;
    QByteArray sourceDigest;
    if (sourceImage.load(source) && !sourceImage.isNull()) {
        sourceDigest = imageDigest(sourceImage);
    }

    const QString existingPath = findExistingSpriteByDigest(destination_folder, sourceDigest);
    if (!existingPath.isEmpty()) {
        return existingPath;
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
