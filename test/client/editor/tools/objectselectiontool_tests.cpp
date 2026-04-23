#include <gtest/gtest.h>

#include <QApplication>
#include <QColor>
#include <QImage>
#include <QPoint>
#include <QRect>
#include <QSize>
#include <QStringList>

#include "editor/layers/objectLayer.h"
#include "editor/tools/objectselectiontool.h"

namespace {

QImage makeSprite(int width = 10, int height = 6, const QColor& color = QColor(70, 150, 210, 255))
{
    QImage sprite(width, height, QImage::Format_ARGB32);
    sprite.fill(Qt::transparent);

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            sprite.setPixelColor(x, y, color);
        }
    }

    return sprite;
}

QRect expectedBoundingRect(const QPoint& center, const QSize& size)
{
    return QRect(center.x() - size.width() / 2,
                 center.y() - size.height() / 2,
                 size.width(),
                 size.height());
}

QRect expectedSelectionOverlay(const QPoint& center, const QSize& size)
{
    return expectedBoundingRect(center, size).adjusted(-6, -6, 6, 6);
}

QRect expectedSelectionOverlay(const QPoint& firstCenter, const QPoint& secondCenter, const QSize& size)
{
    return expectedBoundingRect(firstCenter, size)
        .united(expectedBoundingRect(secondCenter, size))
        .adjusted(-6, -6, 6, 6);
}

} // namespace

TEST(ObjectSelectionToolInitializationTest, DefaultStateStartsNeutralWithoutAnySelectionOrMovement) {
    ObjectSelectionTool tool;

    EXPECT_FALSE(tool.isSelecting());
    EXPECT_FALSE(tool.isMoving());
    EXPECT_FALSE(tool.hasSelection());
    EXPECT_EQ(tool.selectedLayerId(), -1);
    EXPECT_TRUE(tool.selectedObjectIds().isEmpty());
    EXPECT_EQ(tool.selectionRectWorld(), QRect());
}

TEST(ObjectSelectionToolSelectionTest, ClickSelectionChoosesOneObjectAndClickingEmptySpaceClearsEverything) {
    ObjectSelectionTool tool;
    ObjectLayer layer(nullptr, 21, "Objects", 160, 120);
    const QImage sprite = makeSprite(10, 6, QColor(120, 180, 75, 255));

    ASSERT_TRUE(layer.placeSpriteImageAt(sprite, QPoint(20, 20), 5, "tree"));

    ASSERT_TRUE(tool.beginSelection(&layer, QPoint(20, 20), QPoint(100, 100)));
    EXPECT_TRUE(tool.isSelecting());

    tool.finishSelection(&layer);

    EXPECT_FALSE(tool.isSelecting());
    EXPECT_TRUE(tool.hasSelection());
    EXPECT_EQ(tool.selectedLayerId(), 21);
    EXPECT_EQ(tool.selectedObjectIds(), QStringList{QString("tree")});
    EXPECT_EQ(tool.selectionRectWorld(), expectedSelectionOverlay(QPoint(20, 20), sprite.size()));
    EXPECT_TRUE(tool.selectionContains(QPoint(20, 20), &layer));

    ASSERT_TRUE(tool.beginSelection(&layer, QPoint(90, 90), QPoint(120, 120)));
    tool.finishSelection(&layer);

    EXPECT_FALSE(tool.hasSelection());
    EXPECT_EQ(tool.selectedLayerId(), -1);
    EXPECT_TRUE(tool.selectedObjectIds().isEmpty());
    EXPECT_EQ(tool.selectionRectWorld(), QRect());
}

TEST(ObjectSelectionToolSelectionTest, DragSelectionNormalizesTheRectangleAndKeepsEveryIntersectingObject) {
    ObjectSelectionTool tool;
    ObjectLayer layer(nullptr, 22, "Objects", 220, 140);
    const QImage sprite = makeSprite(10, 6, QColor(200, 90, 145, 255));

    ASSERT_TRUE(layer.placeSpriteImageAt(sprite, QPoint(20, 20), 5, "left"));
    ASSERT_TRUE(layer.placeSpriteImageAt(sprite, QPoint(60, 40), 5, "right"));
    ASSERT_TRUE(layer.placeSpriteImageAt(sprite, QPoint(150, 90), 5, "far"));

    ASSERT_TRUE(tool.beginSelection(&layer, QPoint(80, 50), QPoint(180, 130)));
    tool.updateSelection(QPoint(10, 10), QPoint(110, 70));

    EXPECT_TRUE(tool.isSelecting());
    EXPECT_EQ(tool.selectionRectWorld(), QRect(QPoint(80, 50), QPoint(10, 10)).normalized());

    tool.finishSelection(&layer);

    EXPECT_FALSE(tool.isSelecting());
    EXPECT_TRUE(tool.hasSelection());
    EXPECT_EQ(tool.selectedLayerId(), 22);
    EXPECT_TRUE(tool.selectedObjectIds().contains("left"));
    EXPECT_TRUE(tool.selectedObjectIds().contains("right"));
    EXPECT_FALSE(tool.selectedObjectIds().contains("far"));
    EXPECT_EQ(tool.selectedObjectIds().size(), 2);
    EXPECT_EQ(tool.selectionRectWorld(), expectedSelectionOverlay(QPoint(20, 20), QPoint(60, 40), sprite.size()));
}

TEST(ObjectSelectionToolSelectionTest, ToggleSelectionAddsRemovesObjectsAndSwitchesToTheNewLayerWhenNeeded) {
    ObjectSelectionTool tool;
    ObjectLayer firstLayer(nullptr, 23, "Layer A", 200, 120);
    ObjectLayer secondLayer(nullptr, 24, "Layer B", 200, 120);
    const QImage sprite = makeSprite(8, 8, QColor(50, 130, 220, 255));

    ASSERT_TRUE(firstLayer.placeSpriteImageAt(sprite, QPoint(20, 20), 5, "a"));
    ASSERT_TRUE(firstLayer.placeSpriteImageAt(sprite, QPoint(60, 20), 5, "b"));
    ASSERT_TRUE(secondLayer.placeSpriteImageAt(sprite, QPoint(80, 60), 5, "c"));

    EXPECT_FALSE(tool.toggleObject(nullptr, "a"));
    EXPECT_FALSE(tool.toggleObject(&firstLayer, QString()));

    ASSERT_TRUE(tool.toggleObject(&firstLayer, "a"));
    EXPECT_EQ(tool.selectedLayerId(), 23);
    EXPECT_EQ(tool.selectedObjectIds(), QStringList{QString("a")});

    ASSERT_TRUE(tool.toggleObject(&firstLayer, "b"));
    EXPECT_EQ(tool.selectedLayerId(), 23);
    EXPECT_TRUE(tool.selectedObjectIds().contains("a"));
    EXPECT_TRUE(tool.selectedObjectIds().contains("b"));
    EXPECT_EQ(tool.selectedObjectIds().size(), 2);

    ASSERT_TRUE(tool.toggleObject(&firstLayer, "a"));
    EXPECT_EQ(tool.selectedObjectIds(), QStringList{QString("b")});
    EXPECT_EQ(tool.selectionRectWorld(), expectedSelectionOverlay(QPoint(60, 20), sprite.size()));

    ASSERT_TRUE(tool.toggleObject(&secondLayer, "c"));
    EXPECT_EQ(tool.selectedLayerId(), 24);
    EXPECT_EQ(tool.selectedObjectIds(), QStringList{QString("c")});
    EXPECT_EQ(tool.selectionRectWorld(), expectedSelectionOverlay(QPoint(80, 60), sprite.size()));

    ASSERT_TRUE(tool.toggleObject(&secondLayer, "c"));
    EXPECT_FALSE(tool.hasSelection());
    EXPECT_EQ(tool.selectedLayerId(), -1);
    EXPECT_EQ(tool.selectionRectWorld(), QRect());
}

TEST(ObjectSelectionToolMoveTest, MovingSelectedObjectsRequiresAHitInsideSelectionAndReturnsTheAccumulatedDelta) {
    ObjectSelectionTool tool;
    ObjectLayer layer(nullptr, 25, "Objects", 220, 140);
    const QImage sprite = makeSprite(8, 8, QColor(210, 80, 80, 255));

    ASSERT_TRUE(layer.placeSpriteImageAt(sprite, QPoint(20, 20), 5, "target"));
    tool.setSelection(layer.getId(), QStringList{QString("target")}, &layer);

    EXPECT_FALSE(tool.beginMove(&layer, QPoint(150, 100)));
    EXPECT_FALSE(tool.isMoving());

    ASSERT_TRUE(tool.beginMove(&layer, QPoint(20, 20)));
    EXPECT_TRUE(tool.isMoving());
    EXPECT_FALSE(tool.updateMove(&layer, QPoint(20, 20)));

    ASSERT_TRUE(tool.updateMove(&layer, QPoint(26, 25)));
    EXPECT_EQ(layer.objectIdAt(QPoint(26, 25)), QString("target"));
    EXPECT_TRUE(tool.selectionContains(QPoint(26, 25), &layer));

    ASSERT_TRUE(tool.updateMove(&layer, QPoint(30, 31)));
    EXPECT_EQ(layer.objectIdAt(QPoint(30, 31)), QString("target"));
    EXPECT_EQ(tool.selectionRectWorld(), expectedSelectionOverlay(QPoint(30, 31), sprite.size()));

    const QPoint totalDelta = tool.finishMove();
    EXPECT_FALSE(tool.isMoving());
    EXPECT_EQ(totalDelta, QPoint(10, 11));
    EXPECT_EQ(tool.finishMove(), QPoint());
}

TEST(ObjectSelectionToolStateTest, RemovingTheLastSelectedObjectClearsTheSelectionState) {
    ObjectSelectionTool tool;
    ObjectLayer layer(nullptr, 27, "Objects", 180, 120);
    const QImage sprite = makeSprite(8, 8, QColor(80, 180, 120, 255));

    ASSERT_TRUE(layer.placeSpriteImageAt(sprite, QPoint(30, 30), 5, "only"));

    tool.setSelection(layer.getId(), QStringList{QString("only")}, &layer);
    ASSERT_TRUE(tool.hasSelection());

    tool.removeObjectsFromSelection(layer.getId(), QStringList{QString("only")}, &layer);

    EXPECT_FALSE(tool.hasSelection());
    EXPECT_EQ(tool.selectedLayerId(), -1);
    EXPECT_TRUE(tool.selectedObjectIds().isEmpty());
    EXPECT_EQ(tool.selectionRectWorld(), QRect());
}

TEST(ObjectSelectionToolStateTest, SetSelectionRemoveObjectsAndClearCanKeepTheOverlayRectangleWhenRequested) {
    ObjectSelectionTool tool;
    ObjectLayer layer(nullptr, 26, "Objects", 220, 140);
    const QImage sprite = makeSprite(10, 6, QColor(170, 120, 30, 255));

    ASSERT_TRUE(layer.placeSpriteImageAt(sprite, QPoint(20, 20), 5, "left"));
    ASSERT_TRUE(layer.placeSpriteImageAt(sprite, QPoint(60, 20), 5, "right"));

    tool.setSelection(layer.getId(), QStringList{QString("left"), QString("right")}, &layer);
    EXPECT_TRUE(tool.hasSelection());
    EXPECT_EQ(tool.selectionRectWorld(), expectedSelectionOverlay(QPoint(20, 20), QPoint(60, 20), sprite.size()));

    tool.removeObjectsFromSelection(999, QStringList{QString("left")}, &layer);
    EXPECT_EQ(tool.selectedObjectIds(), (QStringList{QString("left"), QString("right")}));

    tool.removeObjectsFromSelection(layer.getId(), QStringList{QString("left")}, &layer);
    EXPECT_EQ(tool.selectedObjectIds(), QStringList{QString("right")});
    EXPECT_EQ(tool.selectionRectWorld(), expectedSelectionOverlay(QPoint(60, 20), sprite.size()));

    const QRect preservedOverlay = tool.selectionRectWorld();
    tool.clear(false);

    EXPECT_FALSE(tool.hasSelection());
    EXPECT_FALSE(tool.isSelecting());
    EXPECT_FALSE(tool.isMoving());
    EXPECT_EQ(tool.selectedLayerId(), -1);
    EXPECT_EQ(tool.selectionRectWorld(), preservedOverlay);
    EXPECT_FALSE(tool.selectionContains(QPoint(60, 20), &layer));
}

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
    QApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
