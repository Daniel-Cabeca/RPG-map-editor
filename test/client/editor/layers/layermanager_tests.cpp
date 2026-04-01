#include <gtest/gtest.h>

#include <QApplication>
#include <QPoint>
#include <QSize>
#include <QString>
#include <QVector>

#include "editor/assets/sprite_loader.h"
#include "editor/layers/layer.h"
#include "editor/layers/layerType.h"
#include "editor/layers/layermanager.h"

namespace {

QVector<int> layerIdsInOrder(const QVector<Layer*>& layers)
{
    QVector<int> ids;
    ids.reserve(layers.size());
    for (Layer* layer : layers) {
        ids.append(layer->getId());
    }
    return ids;
}

} // namespace

TEST(LayerManagerInitializationTest, DefaultConstructionCreatesOneActiveVisiblePixelLayerMatchingCanvasDimensions) {
    LayerManager manager(320, 240);

    ASSERT_EQ(manager.getLayers().size(), 1);

    Layer* initialLayer = manager.getLayers().first();
    ASSERT_NE(initialLayer, nullptr);
    EXPECT_EQ(initialLayer->getId(), 0);
    EXPECT_EQ(initialLayer->getName(), QString("Pixel Layer 0"));
    EXPECT_EQ(initialLayer->getType(), LayerType::Pixel);
    EXPECT_TRUE(initialLayer->isVisible());
    EXPECT_EQ(initialLayer->getImage().size(), QSize(320, 240));
    EXPECT_EQ(manager.getActiveLayer(), initialLayer);
    EXPECT_EQ(manager.getIdxLayer(initialLayer->getId()), 0);
}

TEST(LayerManagerCreationTest, CreatingPixelAndObjectLayersAddsThemToTheStackAndMakesNewestLayerActive) {
    LayerManager manager(200, 100);
    sprite_loader loader;

    PixelLayer* terrain = manager.createPixelLayer("Terrain");
    ASSERT_NE(terrain, nullptr);
    EXPECT_EQ(terrain->getId(), 1);
    EXPECT_EQ(terrain->getName(), QString("Terrain"));
    EXPECT_EQ(terrain->getType(), LayerType::Pixel);
    EXPECT_EQ(terrain->getImage().size(), QSize(200, 100));
    EXPECT_EQ(manager.getActiveLayer(), terrain);

    ObjectLayer* objects = manager.createObjectLayer(&loader, "Objects");
    ASSERT_NE(objects, nullptr);
    EXPECT_EQ(objects->getId(), 2);
    EXPECT_EQ(objects->getName(), QString("Objects"));
    EXPECT_EQ(objects->getType(), LayerType::Object);
    EXPECT_EQ(objects->getImage().size(), QSize(200, 100));
    EXPECT_EQ(manager.getActiveLayer(), objects);

    EXPECT_EQ(manager.getLayers().size(), 3);
    EXPECT_EQ(manager.getLayer(0), manager.getLayers().at(0));
    EXPECT_EQ(manager.getLayer(1), terrain);
    EXPECT_EQ(manager.getLayer(2), objects);
    EXPECT_EQ(layerIdsInOrder(manager.getLayers()), QVector<int>({0, 1, 2}));
}

TEST(LayerManagerCreationTest, CreatingLayersWithExplicitIdsReusesExistingOnesAndKeepsFutureIdsCollisionFree) {
    LayerManager manager(90, 60);

    Layer* remotePixel = manager.createLayerWithId(LayerType::Pixel, 5, "Remote Pixel", 90, 60);
    ASSERT_NE(remotePixel, nullptr);
    EXPECT_EQ(remotePixel->getId(), 5);
    EXPECT_EQ(remotePixel->getType(), LayerType::Pixel);
    EXPECT_EQ(remotePixel->getImage().size(), QSize(90, 60));
    EXPECT_EQ(manager.getLayers().size(), 2);

    Layer* duplicate = manager.createLayerWithId(LayerType::Pixel, 5, "Ignored", 10, 10);
    EXPECT_EQ(duplicate, remotePixel);
    EXPECT_EQ(manager.getLayers().size(), 2);

    EXPECT_EQ(manager.createLayerWithId(LayerType::unknown, 99, "Invalid", 10, 10), nullptr);

    ObjectLayer* localObjectLayer = manager.createObjectLayer(nullptr, "Local Objects");
    ASSERT_NE(localObjectLayer, nullptr);
    EXPECT_EQ(localObjectLayer->getId(), 6);
    EXPECT_EQ(localObjectLayer->getType(), LayerType::Object);
}

TEST(LayerManagerOrderingTest, PriorityOperationsAndIndexedMovesReorderLayersFromBackgroundToForeground) {
    LayerManager manager(150, 150);
    manager.createPixelLayer("Middle");
    manager.createObjectLayer(nullptr, "Top");

    ASSERT_EQ(layerIdsInOrder(manager.getLayers()), QVector<int>({0, 1, 2}));

    manager.priorityLayerUp(1);
    EXPECT_EQ(layerIdsInOrder(manager.getLayers()), QVector<int>({0, 2, 1}));

    manager.priorityLayerUp(1);
    EXPECT_EQ(layerIdsInOrder(manager.getLayers()), QVector<int>({0, 2, 1}));

    manager.priorityLayerDown(2);
    EXPECT_EQ(layerIdsInOrder(manager.getLayers()), QVector<int>({2, 0, 1}));

    manager.moveLayerToIdx(1, 0);
    EXPECT_EQ(layerIdsInOrder(manager.getLayers()), QVector<int>({1, 2, 0}));

    manager.moveLayerToIdx(1, 100);
    EXPECT_EQ(layerIdsInOrder(manager.getLayers()), QVector<int>({2, 0, 1}));

    manager.moveLayerToIdx(999, 1);
    EXPECT_EQ(layerIdsInOrder(manager.getLayers()), QVector<int>({2, 0, 1}));
}

TEST(LayerManagerStateTest, VisibilityOffsetAndActiveLayerSelectionOnlyAffectTheTargetLayer) {
    LayerManager manager(128, 96);
    PixelLayer* secondLayer = manager.createPixelLayer("Second");
    ASSERT_NE(secondLayer, nullptr);

    Layer* firstLayer = manager.getLayer(0);
    ASSERT_NE(firstLayer, nullptr);
    ASSERT_NE(firstLayer, secondLayer);

    manager.toggleLayerVisibility(secondLayer->getId());
    EXPECT_FALSE(secondLayer->isVisible());
    EXPECT_TRUE(firstLayer->isVisible());

    manager.setLayerOffset(secondLayer->getId(), QPoint(10, -4));
    manager.moveLayerOffset(secondLayer->getId(), QPoint(-3, 9));
    EXPECT_EQ(secondLayer->getOffset(), QPoint(7, 5));
    EXPECT_EQ(firstLayer->getOffset(), QPoint(0, 0));

    manager.resetLayerOffset(secondLayer->getId());
    EXPECT_EQ(secondLayer->getOffset(), QPoint(0, 0));

    manager.setActiveLayer(0);
    EXPECT_EQ(manager.getActiveLayer(), firstLayer);

    manager.setActiveLayer(999);
    EXPECT_EQ(manager.getActiveLayer(), firstLayer);

    manager.toggleLayerVisibility(999);
    manager.setLayerOffset(999, QPoint(1, 1));
    manager.moveLayerOffset(999, QPoint(1, 1));
    manager.resetLayerOffset(999);
    EXPECT_TRUE(firstLayer->isVisible());
    EXPECT_FALSE(secondLayer->isVisible());
    EXPECT_EQ(firstLayer->getOffset(), QPoint(0, 0));
    EXPECT_EQ(secondLayer->getOffset(), QPoint(0, 0));
}

TEST(LayerManagerLockingTest, LockingIsExclusiveExceptForOwnerAndSupportsForcedUnlock) {
    LayerManager manager;
    Layer* layer = manager.getLayer(0);
    ASSERT_NE(layer, nullptr);

    EXPECT_TRUE(manager.lockLayer(0, 7, "Alice"));
    EXPECT_TRUE(layer->isLocked());
    EXPECT_EQ(layer->lockedByUserId(), 7);
    EXPECT_EQ(layer->lockedByUsername(), QString("Alice"));

    EXPECT_FALSE(manager.lockLayer(0, 8, "Bob"));
    EXPECT_EQ(layer->lockedByUserId(), 7);
    EXPECT_EQ(layer->lockedByUsername(), QString("Alice"));

    EXPECT_TRUE(manager.lockLayer(0, 7, "Alice"));
    EXPECT_FALSE(manager.unlockLayer(0, 8, false));
    EXPECT_TRUE(layer->isLocked());

    EXPECT_TRUE(manager.unlockLayer(0, 8, true));
    EXPECT_FALSE(layer->isLocked());
    EXPECT_EQ(layer->lockedByUserId(), -1);
    EXPECT_TRUE(layer->lockedByUsername().isEmpty());

    EXPECT_FALSE(manager.lockLayer(999, 1, "Ghost"));
    EXPECT_FALSE(manager.unlockLayer(999, 1, true));
}

TEST(LayerManagerRemovalTest, RemovingLayersKeepsAtLeastOneLayerAndRetargetsTheActiveLayerSafely) {
    LayerManager manager;

    manager.removeLayer(0);
    ASSERT_EQ(manager.getLayers().size(), 1);
    ASSERT_NE(manager.getLayer(0), nullptr);
    EXPECT_EQ(manager.getActiveLayer(), manager.getLayer(0));

    Layer* secondLayer = manager.createPixelLayer("Second");
    Layer* thirdLayer = manager.createObjectLayer(nullptr, "Third");
    ASSERT_NE(secondLayer, nullptr);
    ASSERT_NE(thirdLayer, nullptr);
    ASSERT_EQ(manager.getActiveLayer(), thirdLayer);
    ASSERT_EQ(manager.getLayers().size(), 3);

    manager.removeLayer(thirdLayer->getId());
    EXPECT_EQ(manager.getLayers().size(), 2);
    EXPECT_EQ(manager.getLayer(thirdLayer->getId()), nullptr);
    EXPECT_EQ(manager.getActiveLayer(), manager.getLayer(0));

    manager.removeLayer(0);
    EXPECT_EQ(manager.getLayers().size(), 1);
    EXPECT_EQ(manager.getLayer(0), nullptr);
    EXPECT_EQ(manager.getActiveLayer(), secondLayer);

    manager.removeLayer(secondLayer->getId());
    EXPECT_EQ(manager.getLayers().size(), 1);
    EXPECT_EQ(manager.getActiveLayer(), secondLayer);
}

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
    QApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
