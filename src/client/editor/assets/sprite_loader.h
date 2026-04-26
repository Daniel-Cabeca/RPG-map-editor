#ifndef SPRITE_LOADER_H
#define SPRITE_LOADER_H

#include <QByteArray>
#include <QImage>
#include <QVector>
#include <QFileDialog>
#include <QString>
#include <filesystem>

class QWidget;

class sprite_loader
{
public:
    explicit sprite_loader(const QString& projectId = QString());
    bool addSprite(QWidget* parent = nullptr, QVector<QImage>* importedSprites = nullptr);
    bool addSpriteImage(const QImage& image, bool persistToProjectFolder = false);

    static bool removeProjectSpriteFolders(const QString& projectId);

    const QImage select_sprite(int new_sprite_id);
    bool toggle_sprite_selection(int sprite_id);
    void setSelectedSprites(const QVector<int>& indices);
    void clear_selection();
    const QImage get_selectedSprite() const;
    QImage getSprite(int index) const;
    const QVector<QImage>& getSprites() const;
    QVector<int> getSelectedIndices() const { return selected_indices; }
    int getSelectedIndex() const;
    int getRandomSelectedIndex() const;
    bool isSelected(int sprite_id) const;
    bool containsSprite(const QImage& image) const;

    float getEspacement() const;
    void setEspacement(int pourcentage);

private:
    QVector<QImage> sprites_loaded;
    QVector<int> selected_indices;
    QString m_projectId;

    QString resolveSharedAssetsDir() const;
    QString resolveProjectAssetsDir() const;
    QString resolveLegacyProjectAssetsDir() const;
    QString resolveImportDestinationDir() const;
    QString projectFolderName() const;
    QString persistSpriteImage(const QImage& image) const;
    QString findExistingSpriteByDigest(const QString& folderPath, const QByteArray& digest) const;

    std::vector<std::string> retrieve_from_path(const std::string& path) const;
    bool load_from_path(const QString& path, bool deduplicate = false);
    QString copyTo(const QString& source, const QString& destinationFolder);

    float espacement_objets = 1.0f;
};

#endif // SPRITE_LOADER_H
