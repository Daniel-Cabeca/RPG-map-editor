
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
        load_from_path(path);
    }

    if (!sprites_loaded.isEmpty()) {
        selected_index = 0;
    }
}

void sprite_loader::addSprite()
{
    QFileDialog find_files(nullptr);
    find_files.setWindowTitle("Choisissez le(s) sprite(s) à ajouter");
    find_files.setFileMode(QFileDialog::ExistingFiles);
    find_files.setNameFilter("Images PNG (*.png)");
    find_files.setOption(QFileDialog::DontUseNativeDialog, false);
    find_files.setStyleSheet("");

    const QString assetsDir = resolve_assets_dir();
    if (!assetsDir.isEmpty()) {
        find_files.setDirectory(assetsDir);
    }

    if (!find_files.exec()) {
        return;
    }

    const QStringList files = find_files.selectedFiles();
    for (const QString& file : files) {
        if (!assetsDir.isEmpty()) {
            copyTo(file, assetsDir);
            load_from_path(QDir(assetsDir).filePath(QFileInfo(file).fileName()).toStdString());
        } else {
            load_from_path(file.toStdString());
        }
    }

    if (selected_index < 0 && !sprites_loaded.isEmpty()) {
        selected_index = 0;
    }
}

const QImage sprite_loader::select_sprite(int new_sprite_id)
{
    if (new_sprite_id >= 0 && new_sprite_id < sprites_loaded.size()) {
        selected_index = new_sprite_id;
    }
    return get_selectedSprite();
}

void sprite_loader::clear_selection()
{
    selected_index = -1;
}

const QImage sprite_loader::get_selectedSprite() const
{
    if (sprites_loaded.isEmpty()) {
        return QImage();
    }

    if (selected_index >= 0 && selected_index < sprites_loaded.size()) {
        return sprites_loaded[selected_index];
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

void sprite_loader::load_from_path(const std::string& path)
{
    const QString pathQ = QString::fromStdString(path);

    if (!pathQ.endsWith(".png", Qt::CaseInsensitive)) {
        return;
    }

    QImage image;
    if (!image.load(pathQ) || image.isNull()) {
        qWarning() << "Échec du chargement du sprite :" << pathQ;
        return;
    }

    sprites_loaded.append(image);
}

void sprite_loader::copyTo(const QString &source, const QString &destination_folder)
{
    QDir().mkpath(destination_folder);

    const QString only_name = QFileInfo(source).fileName();
    const QString destination_check = QDir(destination_folder).filePath(only_name);

    if (QFileInfo(source).absoluteFilePath() == QFileInfo(destination_check).absoluteFilePath()) {
        return;
    }

    if (QFile::exists(destination_check)) {
        QFile::remove(destination_check);
    }

    QFile::copy(source, destination_check);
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

