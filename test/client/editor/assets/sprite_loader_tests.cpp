#include <gtest/gtest.h>

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QSet>
#include <QTemporaryDir>
#include <QVector>

#define private public
#include "editor/assets/sprite_loader.h"
#undef private

namespace {

QString assetsDirFromBuild() {
#ifdef APP_ASSETS_DIR
    return QString::fromUtf8(APP_ASSETS_DIR);
#else
    return QString();
#endif
}

QString createImageFile(const QString& directory,
                        const QString& fileName,
                        const QSize& size = QSize(8, 8),
                        const QImage::Format format = QImage::Format_ARGB32)
{
    QImage image(size, format);
    image.fill(qRgba(12, 34, 56, 180));

    const QString filePath = QDir(directory).filePath(fileName);
    EXPECT_TRUE(image.save(filePath)) << filePath.toStdString();
    return filePath;
}

} // namespace

TEST(SpriteLoaderInitializationTest, LoadsAllDefaultPngSpritesFromSharedAssetsLibrary) {
    const QString assetsDir = assetsDirFromBuild();
    ASSERT_FALSE(assetsDir.isEmpty());

    const QDir dir(assetsDir);
    ASSERT_TRUE(dir.exists()) << assetsDir.toStdString();

    const QStringList expectedPngs = dir.entryList({"*.png"}, QDir::Files, QDir::Name);
    ASSERT_FALSE(expectedPngs.isEmpty());

    sprite_loader loader;

    EXPECT_EQ(loader.getSprites().size(), expectedPngs.size());
    for (const QImage& sprite : loader.getSprites()) {
        EXPECT_FALSE(sprite.isNull());
    }
}

TEST(SpriteLoaderSelectionTest, SelectingOneSpriteMatchesSingleActiveSelectionWorkflow) {
    sprite_loader loader;
    ASSERT_GE(loader.getSprites().size(), 2);

    const QImage chosen = loader.select_sprite(1);

    EXPECT_EQ(loader.getSelectedIndices(), QVector<int>({1}));
    EXPECT_EQ(loader.getSelectedIndex(), 1);
    EXPECT_EQ(chosen, loader.getSprite(1));
    EXPECT_TRUE(loader.isSelected(1));
    EXPECT_FALSE(loader.isSelected(0));
}

TEST(SpriteLoaderSelectionTest, InvalidSingleSelectionClearsCurrentSelection) {
    sprite_loader loader;
    ASSERT_FALSE(loader.getSprites().isEmpty());

    loader.select_sprite(0);
    ASSERT_EQ(loader.getSelectedIndex(), 0);

    const QImage chosen = loader.select_sprite(-1);

    EXPECT_TRUE(chosen.isNull());
    EXPECT_TRUE(loader.getSelectedIndices().isEmpty());
    EXPECT_EQ(loader.getSelectedIndex(), -1);
    EXPECT_TRUE(loader.get_selectedSprite().isNull());
}

TEST(SpriteLoaderSelectionTest, MultipleSelectionKeepsUniqueValidIndicesOnly) {
    sprite_loader loader;
    ASSERT_GE(loader.getSprites().size(), 3);

    loader.setSelectedSprites({2, 0, 2, -5, 5000, 1});

    EXPECT_EQ(loader.getSelectedIndices(), QVector<int>({2, 0, 1}));
    EXPECT_EQ(loader.getSelectedIndex(), 1);
    EXPECT_TRUE(loader.isSelected(0));
    EXPECT_TRUE(loader.isSelected(1));
    EXPECT_TRUE(loader.isSelected(2));
    EXPECT_FALSE(loader.isSelected(3));
}

TEST(SpriteLoaderSelectionTest, ToggleSelectionAddsAndRemovesSpritesForMultiObjectBrushChoice) {
    sprite_loader loader;
    ASSERT_GE(loader.getSprites().size(), 2);

    EXPECT_TRUE(loader.toggle_sprite_selection(0));
    EXPECT_TRUE(loader.toggle_sprite_selection(1));
    EXPECT_EQ(loader.getSelectedIndices(), QVector<int>({0, 1}));

    EXPECT_FALSE(loader.toggle_sprite_selection(0));
    EXPECT_EQ(loader.getSelectedIndices(), QVector<int>({1}));

    EXPECT_FALSE(loader.toggle_sprite_selection(-1));
    EXPECT_FALSE(loader.toggle_sprite_selection(loader.getSprites().size()));
    EXPECT_EQ(loader.getSelectedIndices(), QVector<int>({1}));
}

TEST(SpriteLoaderSelectionTest, RandomSelectionAlwaysReturnsOneOfTheSelectedSprites) {
    sprite_loader loader;
    ASSERT_GE(loader.getSprites().size(), 3);

    loader.setSelectedSprites({0, 2});

    QSet<int> observed;
    for (int i = 0; i < 200; ++i) {
        const int selected = loader.getRandomSelectedIndex();
        EXPECT_TRUE(selected == 0 || selected == 2);
        observed.insert(selected);
    }

    EXPECT_TRUE(observed.contains(0));
    EXPECT_TRUE(observed.contains(2));
}

TEST(SpriteLoaderImportTest, LoadsImportedPngSpritesAndRejectsOtherFormats) {
    sprite_loader loader;
    const int initialCount = loader.getSprites().size();

    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());

    const QString pngPath = createImageFile(dir.path(), "custom_tree.png");
    const QString bmpPath = createImageFile(dir.path(), "custom_tree.bmp", QSize(8, 8), QImage::Format_RGB32);

    EXPECT_TRUE(loader.load_from_path(pngPath));
    EXPECT_EQ(loader.getSprites().size(), initialCount + 1);
    EXPECT_FALSE(loader.getSprites().back().isNull());

    EXPECT_FALSE(loader.load_from_path(bmpPath));
    EXPECT_EQ(loader.getSprites().size(), initialCount + 1);
}

// TEST(SpriteLoaderImportTest, CopyToKeepsOriginalNameAndCreatesUniqueNameForDuplicateImports) {
//     sprite_loader loader;

//     QTemporaryDir sourceOne;
//     QTemporaryDir sourceTwo;
//     QTemporaryDir destination;
//     ASSERT_TRUE(sourceOne.isValid());
//     ASSERT_TRUE(sourceTwo.isValid());
//     ASSERT_TRUE(destination.isValid());

//     const QString firstSource = createImageFile(sourceOne.path(), "ruin.png");
//     const QString secondSource = createImageFile(sourceTwo.path(), "ruin.png");

//     const QString firstCopy = loader.copyTo(firstSource, destination.path());
//     const QString secondCopy = loader.copyTo(secondSource, destination.path());

//     EXPECT_TRUE(QFileInfo::exists(firstCopy));
//     EXPECT_TRUE(QFileInfo::exists(secondCopy));
//     EXPECT_NE(firstCopy, secondCopy);
//     EXPECT_EQ(QFileInfo(firstCopy).fileName(), QString("ruin.png"));
//     EXPECT_EQ(QFileInfo(secondCopy).fileName(), QString("ruin_1.png"));
// }

TEST(SpriteLoaderSpacingTest, SpacingParameterUsesPercentageAndKeepsMinimumPositiveDistance) {
    sprite_loader loader;

    loader.setEspacement(250);
    EXPECT_FLOAT_EQ(loader.getEspacement(), 2.5f);

    loader.setEspacement(0);
    EXPECT_FLOAT_EQ(loader.getEspacement(), 0.05f);

    loader.setEspacement(3);
    EXPECT_FLOAT_EQ(loader.getEspacement(), 0.05f);

    loader.setEspacement(5);
    EXPECT_FLOAT_EQ(loader.getEspacement(), 0.05f);
}

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
    QApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
