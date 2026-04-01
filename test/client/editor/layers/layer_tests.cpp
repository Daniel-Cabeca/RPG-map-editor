#include <gtest/gtest.h>

#include <QApplication>
#include <QColor>
#include <QImage>
#include <QPen>
#include <QPoint>
#include <QString>

#include "editor/layers/layer.h"
#include "editor/layers/objectLayer.h"
#include "editor/layers/pixelLayer.h"

namespace {

bool isFullyTransparentAt(const QImage& image, const QPoint& point)
{
    return image.valid(point) && image.pixelColor(point).alpha() == 0;
}

} // namespace

TEST(LayerInitializationTest, DefaultConstructorCreatesVisibleTransparentLayerWithNeutralState) {
    Layer layer;

    EXPECT_EQ(layer.getId(), 0);
    EXPECT_TRUE(layer.getName().isEmpty());
    EXPECT_TRUE(layer.isVisible());
    EXPECT_EQ(layer.getOffset(), QPoint(0, 0));
    EXPECT_FALSE(layer.isLocked());
    EXPECT_EQ(layer.lockedByUserId(), -1);
    EXPECT_TRUE(layer.lockedByUsername().isEmpty());

    const QImage& image = layer.getImage();
    EXPECT_EQ(image.size(), QSize(1500, 1500));
    EXPECT_EQ(image.format(), QImage::Format_ARGB32);
    EXPECT_TRUE(isFullyTransparentAt(image, QPoint(0, 0)));
    EXPECT_TRUE(isFullyTransparentAt(image, QPoint(1499, 1499)));
}

TEST(LayerInitializationTest, ParameterizedConstructorPreservesIdentityAndRequestedDimensions) {
    Layer layer(17, "Terrain", 640, 480);

    EXPECT_EQ(layer.getId(), 17);
    EXPECT_EQ(layer.getName(), QString("Terrain"));
    EXPECT_TRUE(layer.isVisible());
    EXPECT_EQ(layer.getImage().size(), QSize(640, 480));
    EXPECT_TRUE(isFullyTransparentAt(layer.getImage(), QPoint(0, 0)));
    EXPECT_TRUE(isFullyTransparentAt(layer.getImage(), QPoint(639, 479)));
}

TEST(LayerMetadataTest, RenamingAndVisibilityTogglingReflectLayerManagementState) {
    Layer layer(3, "Initial", 64, 64);

    layer.setName("Background");
    EXPECT_EQ(layer.getName(), QString("Background"));

    layer.toggleVisibility();
    EXPECT_FALSE(layer.isVisible());

    layer.toggleVisibility();
    EXPECT_TRUE(layer.isVisible());
}

TEST(LayerOffsetTest, OffsetOperationsOnlyChangeVisualPlacementMetadata) {
    Layer layer(9, "Decor", 32, 32);
    layer.getImage().setPixelColor(10, 11, QColor(200, 10, 10, 255));
    const QImage beforeOffset = layer.getImage();

    layer.setOffset(QPoint(12, -4));
    EXPECT_EQ(layer.getOffset(), QPoint(12, -4));

    layer.moveOffset(QPoint(-2, 9));
    EXPECT_EQ(layer.getOffset(), QPoint(10, 5));

    layer.resetOffset();
    EXPECT_EQ(layer.getOffset(), QPoint(0, 0));

    EXPECT_EQ(layer.getImage(), beforeOffset);
    EXPECT_EQ(layer.getImage().pixelColor(10, 11), QColor(200, 10, 10, 255));
}

TEST(LayerLockTest, LockStoresEditorIdentityAndUnlockRestoresSharedAccessState) {
    Layer layer(5, "Objects", 100, 100);

    layer.lock(42, "Alice");
    EXPECT_TRUE(layer.isLocked());
    EXPECT_EQ(layer.lockedByUserId(), 42);
    EXPECT_EQ(layer.lockedByUsername(), QString("Alice"));

    layer.unlock();
    EXPECT_FALSE(layer.isLocked());
    EXPECT_EQ(layer.lockedByUserId(), -1);
    EXPECT_TRUE(layer.lockedByUsername().isEmpty());
}

TEST(LayerBehaviorTest, BaseClassDrawAndEraseAreNoOpsUntilSpecializedByConcreteLayerTypes) {
    Layer layer(11, "Base", 40, 40);
    layer.getImage().setPixelColor(5, 5, QColor(0, 120, 220, 255));
    const QImage before = layer.getImage();

    const QPen pen(QColor(255, 0, 0, 255), 7);
    layer.dessiner(QPoint(2, 2), QPoint(25, 25), pen, StrokeShape::Square);
    layer.supprimer(QPoint(2, 2), QPoint(25, 25), 9.0f, StrokeShape::Diamond);

    EXPECT_EQ(layer.getImage(), before);
}

TEST(LayerTypeTest, BaseLayerFallsBackToUnknownTypeWhenItIsNotPixelOrObject) {
    Layer layer(1, "Generic", 20, 20);

    EXPECT_EQ(layer.getType(), LayerType::unknown);
}

TEST(LayerTypeTest, RuntimeTypeDetectionRecognizesPixelAndObjectLayers) {
    PixelLayer pixelLayer(2, "Pixels", 50, 50);
    ObjectLayer objectLayer;

    EXPECT_EQ(pixelLayer.getType(), LayerType::Pixel);
    EXPECT_EQ(objectLayer.getType(), LayerType::Object);
}

TEST(LayerImageReplacementTest, ReplacingUnderlyingImageKeepsNewCanvasUntouchedByOffsetMetadata) {
    Layer layer(8, "Imported", 10, 10);
    QImage imported(6, 4, QImage::Format_ARGB32);
    imported.fill(QColor(15, 25, 35, 180));

    layer.setOffset(QPoint(4, 7));
    layer.setImage(imported);

    EXPECT_EQ(layer.getImage().size(), QSize(6, 4));
    EXPECT_EQ(layer.getImage().pixelColor(2, 1), QColor(15, 25, 35, 180));
    EXPECT_EQ(layer.getOffset(), QPoint(4, 7));
}

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
    QApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
