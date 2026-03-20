// ============================================
// Fichier : sprite_loader.cpp
// Description : Gère le chargement des sprites, y compris les sprites par défaut
//               présents dans res/assets.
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

QStringList candidate_asset_dirs()
{
    QStringList dirs;

#ifdef APP_ASSETS_DIR
    dirs << QString::fromUtf8(APP_ASSETS_DIR);
#endif

    const QString appDir = QCoreApplication::applicationDirPath();
    dirs << QDir(appDir).absoluteFilePath("../../res/assets");
    dirs << QDir(appDir).absoluteFilePath("../../../res/assets");
    dirs << QDir(appDir).absoluteFilePath("../res/assets");
    dirs.removeDuplicates();
    return dirs;
}

QString resolve_assets_dir()
{
    for (const QString& dir : candidate_asset_dirs()) {
        QFileInfo info(dir);
        if (info.exists() && info.isDir()) {
            return info.absoluteFilePath();
        }
    }
    return QString();
}

} // namespace

sprite_loader::sprite_loader()
{
    const QString assetsDir = resolve_assets_dir();
    if (assetsDir.isEmpty()) {
        qWarning() << "Impossible de trouver le dossier des sprites (res/assets).";
        return;
    }

    const std::vector<std::string> paths = retrieve_from_path(assetsDir.toStdString());
    for (const std::string& path : paths) {
        load_from_path(QString::fromStdString(path));
    }
}

bool sprite_loader::addSprite(QWidget* parent)
{
    QFileDialog find_files(parent);
    find_files.setWindowTitle("Choisissez le(s) sprite(s) à ajouter");
    find_files.setFileMode(QFileDialog::ExistingFiles);
    find_files.setNameFilter("Images PNG (*.png)");
    find_files.setOption(QFileDialog::DontUseNativeDialog, true);
    find_files.setStyleSheet(QString());

    const QString assetsDir = resolve_assets_dir();
    if (!assetsDir.isEmpty()) {
        find_files.setDirectory(assetsDir);
    }

    if (find_files.exec() != QDialog::Accepted) {
        return false;
    }

    bool addedAny = false;
    const QStringList files = find_files.selectedFiles();
    for (const QString& file : files) {
        if (file.isEmpty()) {
            continue;
        }

        QImageReader reader(file);
        reader.setAutoTransform(true);
        if (!reader.canRead()) {
            qWarning() << "Le fichier sélectionné n'est pas une image lisible :" << file;
            continue;
        }

        QString loadPath = file;
        if (!assetsDir.isEmpty()) {
            const QString copiedPath = copyTo(file, assetsDir);
            if (!copiedPath.isEmpty()) {
                loadPath = copiedPath;
            }
        }

        addedAny = load_from_path(loadPath) || addedAny;
    }

    return addedAny;
}

const QImage sprite_loader::select_sprite(int new_sprite_id)
{
    if (new_sprite_id >= 0 && new_sprite_id < sprites_loaded.size()) {
        selected_indices = { new_sprite_id };
    } else {
        selected_indices.clear();
    }

    return get_selectedSprite();
}

bool sprite_loader::toggle_sprite_selection(int sprite_id)
{
    if (sprite_id < 0 || sprite_id >= sprites_loaded.size()) {
        return false;
    }

    const int existingIndex = selected_indices.indexOf(sprite_id);
    if (existingIndex >= 0) {
        selected_indices.removeAt(existingIndex);
        return false;
    }

    selected_indices.append(sprite_id);
    return true;
}

void sprite_loader::setSelectedSprites(const QVector<int>& indices)
{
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
    if (sprites_loaded.isEmpty()) {
        return QImage();
    }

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

    return selected_indices.last();
}

int sprite_loader::getRandomSelectedIndex() const
{
    if (selected_indices.isEmpty()) {
        return -1;
    }

    const int randomPos = QRandomGenerator::global()->bounded(selected_indices.size());
    return selected_indices.at(randomPos);
}

bool sprite_loader::isSelected(int sprite_id) const
{
    return selected_indices.contains(sprite_id);
}

std::vector<std::string> sprite_loader::retrieve_from_path(const std::string& path) const
{
    std::vector<std::string> liste_fichiers;

    if (fs::exists(path) && fs::is_directory(path)) {
        for (const auto& entry : fs::directory_iterator(path)) {
            if (!entry.is_regular_file()) {
                continue;
            }
            liste_fichiers.push_back(entry.path().string());
        }
    }

    std::sort(liste_fichiers.begin(), liste_fichiers.end());
    return liste_fichiers;
}

bool sprite_loader::load_from_path(const QString& pathQ)
{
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
        return destinationPath;
    }

    if (QFileInfo::exists(destinationPath)) {
        const QString baseName = sourceInfo.completeBaseName();
        const QString suffix = sourceInfo.suffix();
        int duplicateIndex = 1;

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

float sprite_loader::getEspacement() const
{
    return espacement_objets;
}

void sprite_loader::setEspacement(int pourcentage)
{
    espacement_objets = static_cast<float>(pourcentage) / 100.0f;

    if (espacement_objets < 0.05f) {
        espacement_objets = 0.05f;
    }
}
