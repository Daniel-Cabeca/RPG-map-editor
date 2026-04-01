#include <gtest/gtest.h>

#include <QApplication>
#include <QColor>
#include <QImage>
#include <QPen>
#include <QPoint>
#include <QString>

#include "editor/layers/layerType.h"
#include "editor/layers/pixelLayer.h"

namespace {

bool isTransparentAt(const QImage& image, const QPoint& point)
{
    return image.valid(point) && image.pixelColor(point).alpha() == 0;
}

bool isPaintedAt(const QImage& image, const QPoint& point)
{
    return image.valid(point) && image.pixelColor(point).alpha() > 0;
}

void expectColorNear(const QColor& actual, const QColor& expected, int tolerance = 2)
{
    EXPECT_NEAR(actual.red(), expected.red(), tolerance);
    EXPECT_NEAR(actual.green(), expected.green(), tolerance);
    EXPECT_NEAR(actual.blue(), expected.blue(), tolerance);
    EXPECT_NEAR(actual.alpha(), expected.alpha(), tolerance);
}

} // namespace

TEST(PixelLayerInitializationTest, PixelLayerStartsTransparentWithRequestedIdentityAndCanvasSize) {
    PixelLayer layer(4, "Terrain", 64, 48);

    EXPECT_EQ(layer.getId(), 4);
    EXPECT_EQ(layer.getName(), QString("Terrain"));
    EXPECT_EQ(layer.getType(), LayerType::Pixel);
    EXPECT_TRUE(layer.isVisible());
    EXPECT_EQ(layer.getImage().size(), QSize(64, 48));
    EXPECT_TRUE(isTransparentAt(layer.getImage(), QPoint(0, 0)));
    EXPECT_TRUE(isTransparentAt(layer.getImage(), QPoint(63, 47)));
}

TEST(PixelLayerBrushTest, SingleClickBrushPaintsTheTargetPixelWithTheRequestedColorAndOpacity) {
    PixelLayer layer(1, "Pixels", 80, 80);
    const QColor brushColor(20, 130, 240, 128);
    const QPen pen(brushColor, 9);

    layer.dessiner(QPoint(30, 30), QPoint(30, 30), pen, StrokeShape::Round);

    const QColor center = layer.getImage().pixelColor(30, 30);
    expectColorNear(center, brushColor);
    EXPECT_TRUE(isTransparentAt(layer.getImage(), QPoint(5, 5)));
}

TEST(PixelLayerBrushTest, ContinuousBrushLeavesPaintAlongTheWholeStroke) {
    PixelLayer layer(2, "Pixels", 120, 60);
    const QColor brushColor(220, 60, 70, 255);
    const QPen pen(brushColor, 8);

    layer.dessiner(QPoint(10, 20), QPoint(90, 20), pen, StrokeShape::Round);

    EXPECT_TRUE(isPaintedAt(layer.getImage(), QPoint(10, 20)));
    EXPECT_TRUE(isPaintedAt(layer.getImage(), QPoint(50, 20)));
    EXPECT_TRUE(isPaintedAt(layer.getImage(), QPoint(90, 20)));
    EXPECT_TRUE(isTransparentAt(layer.getImage(), QPoint(50, 40)));
}

class PixelLayerBrushShapeTest : public ::testing::TestWithParam<StrokeShape> {
};

TEST_P(PixelLayerBrushShapeTest, EverySupportedBrushShapePaintsAtTheClickLocation) {
    PixelLayer layer(3, "Pixels", 80, 80);
    const QPen pen(QColor(90, 180, 75, 255), 8);

    layer.dessiner(QPoint(20, 20), QPoint(20, 20), pen, GetParam());

    EXPECT_TRUE(isPaintedAt(layer.getImage(), QPoint(20, 20)));
    EXPECT_TRUE(isTransparentAt(layer.getImage(), QPoint(60, 60)));
}

INSTANTIATE_TEST_SUITE_P(
    SupportedBrushShapes,
    PixelLayerBrushShapeTest,
    ::testing::Values(StrokeShape::Round, StrokeShape::Square, StrokeShape::Diamond));

TEST(PixelLayerBrushShapeSpecificTest, SquareBrushCoversDiagonalPixelsThatRoundAndDiamondLeaveUntouched) {
    const QPen pen(QColor(255, 120, 0, 255), 8);

    PixelLayer squareLayer(5, "Square", 80, 80);
    squareLayer.dessiner(QPoint(20, 20), QPoint(20, 20), pen, StrokeShape::Square);
    EXPECT_TRUE(isPaintedAt(squareLayer.getImage(), QPoint(23, 23)));

    PixelLayer roundLayer(6, "Round", 80, 80);
    roundLayer.dessiner(QPoint(20, 20), QPoint(20, 20), pen, StrokeShape::Round);
    EXPECT_TRUE(isTransparentAt(roundLayer.getImage(), QPoint(23, 23)));

    PixelLayer diamondLayer(7, "Diamond", 80, 80);
    diamondLayer.dessiner(QPoint(20, 20), QPoint(20, 20), pen, StrokeShape::Diamond);
    EXPECT_TRUE(isTransparentAt(diamondLayer.getImage(), QPoint(23, 23)));
}

TEST(PixelLayerEraserTest, EraserMakesPreviouslyPaintedPixelsTransparentAgain) {
    PixelLayer layer(8, "Pixels", 90, 90);
    const QPen pen(QColor(30, 200, 200, 255), 10);

    layer.dessiner(QPoint(40, 40), QPoint(40, 40), pen, StrokeShape::Square);
    ASSERT_TRUE(isPaintedAt(layer.getImage(), QPoint(40, 40)));

    layer.supprimer(QPoint(40, 40), QPoint(40, 40), 10.0f, StrokeShape::Square);

    EXPECT_TRUE(isTransparentAt(layer.getImage(), QPoint(40, 40)));
}

TEST(PixelLayerEraserTest, ContinuousEraserClearsPixelsAllAlongTheStroke) {
    PixelLayer layer(9, "Pixels", 120, 60);
    const QPen pen(QColor(200, 80, 180, 255), 8);

    layer.dessiner(QPoint(10, 20), QPoint(90, 20), pen, StrokeShape::Round);
    ASSERT_TRUE(isPaintedAt(layer.getImage(), QPoint(10, 20)));
    ASSERT_TRUE(isPaintedAt(layer.getImage(), QPoint(50, 20)));
    ASSERT_TRUE(isPaintedAt(layer.getImage(), QPoint(90, 20)));

    layer.supprimer(QPoint(10, 20), QPoint(90, 20), 8.0f, StrokeShape::Round);

    EXPECT_TRUE(isTransparentAt(layer.getImage(), QPoint(10, 20)));
    EXPECT_TRUE(isTransparentAt(layer.getImage(), QPoint(50, 20)));
    EXPECT_TRUE(isTransparentAt(layer.getImage(), QPoint(90, 20)));
}

TEST(PixelLayerSizeGuardTest, ZeroSizedBrushAndEraserStillAffectAtLeastOnePixel) {
    PixelLayer layer(10, "Pixels", 50, 50);
    const QPen tinyPen(QColor(150, 40, 40, 255), 0);

    layer.dessiner(QPoint(25, 25), QPoint(25, 25), tinyPen, StrokeShape::Round);
    EXPECT_TRUE(isPaintedAt(layer.getImage(), QPoint(25, 25)));

    layer.supprimer(QPoint(25, 25), QPoint(25, 25), 0.0f, StrokeShape::Round);
    EXPECT_TRUE(isTransparentAt(layer.getImage(), QPoint(25, 25)));
}

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
    QApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
