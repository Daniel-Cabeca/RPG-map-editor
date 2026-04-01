#include <gtest/gtest.h>

#include <QApplication>
#include <QColor>
#include <QImage>
#include <QPen>
#include <QPoint>

#include "editor/layers/pixelLayer.h"
#include "editor/tools/outilgomme.h"

namespace {

bool isTransparentAt(const QImage& image, const QPoint& point)
{
    return image.valid(point) && image.pixelColor(point).alpha() == 0;
}

bool isPaintedAt(const QImage& image, const QPoint& point)
{
    return image.valid(point) && image.pixelColor(point).alpha() > 0;
}

} // namespace

TEST(OutilGommeInitializationTest, EraserStartsWithSpecFriendlyDefaultsForPixelErasing) {
    outilgomme eraser;

    EXPECT_FLOAT_EQ(eraser.getTailleCurseur(), 5.0f);
    EXPECT_EQ(eraser.getShape(), StrokeShape::Round);
}

TEST(OutilGommeConfigurationTest, CursorSizeAndShapeCanBeChangedThroughTheEditorToolInterface) {
    outilgomme eraser;

    eraser.setTailleCurseur(11.0f);
    EXPECT_FLOAT_EQ(eraser.getTailleCurseur(), 11.0f);

    eraser.updateTailleCurseur(-3.5f);
    EXPECT_FLOAT_EQ(eraser.getTailleCurseur(), 7.5f);

    eraser.updateTailleCurseur(2.0f);
    EXPECT_FLOAT_EQ(eraser.getTailleCurseur(), 9.5f);

    eraser.setShape(StrokeShape::Square);
    EXPECT_EQ(eraser.getShape(), StrokeShape::Square);

    eraser.setShape(StrokeShape::Diamond);
    EXPECT_EQ(eraser.getShape(), StrokeShape::Diamond);
}

TEST(OutilGommePixelEraserTest, SingleClickMakesPreviouslyPaintedPixelsTransparentAgain) {
    PixelLayer layer(1, "Pixels", 90, 90);
    const QPen pen(QColor(20, 130, 240, 255), 9);
    outilgomme eraser;

    layer.dessiner(QPoint(40, 40), QPoint(40, 40), pen, StrokeShape::Square);
    ASSERT_TRUE(isPaintedAt(layer.getImage(), QPoint(40, 40)));

    eraser.setShape(StrokeShape::Square);
    eraser.setTailleCurseur(9.0f);
    eraser.setDernierePosition(QPoint(40, 40));
    eraser.appliquer(QPoint(40, 40), layer);

    EXPECT_TRUE(isTransparentAt(layer.getImage(), QPoint(40, 40)));
    EXPECT_TRUE(isTransparentAt(layer.getImage(), QPoint(43, 43)));
    EXPECT_TRUE(isTransparentAt(layer.getImage(), QPoint(10, 10)));
}

TEST(OutilGommePixelEraserTest, SuccessiveApplicationsCreateAContinuousEraserStrokeAndReuseTheUpdatedLastPosition) {
    PixelLayer layer(2, "Pixels", 100, 100);
    outilgomme eraser;

    layer.getImage().fill(QColor(180, 120, 80, 255));

    eraser.setShape(StrokeShape::Round);
    eraser.setTailleCurseur(6.0f);
    eraser.setDernierePosition(QPoint(10, 10));
    eraser.appliquer(QPoint(10, 50), layer);
    eraser.appliquer(QPoint(50, 50), layer);

    EXPECT_TRUE(isTransparentAt(layer.getImage(), QPoint(10, 10)));
    EXPECT_TRUE(isTransparentAt(layer.getImage(), QPoint(10, 30)));
    EXPECT_TRUE(isTransparentAt(layer.getImage(), QPoint(30, 50)));
    EXPECT_TRUE(isTransparentAt(layer.getImage(), QPoint(50, 50)));

    EXPECT_TRUE(isPaintedAt(layer.getImage(), QPoint(30, 30)));
}

class OutilGommeShapeTest : public ::testing::TestWithParam<StrokeShape> {
};

TEST_P(OutilGommeShapeTest, EverySupportedEraserShapeClearsAtTheClickLocation) {
    PixelLayer layer(3, "Pixels", 80, 80);
    outilgomme eraser;

    layer.getImage().fill(QColor(90, 180, 75, 255));

    eraser.setShape(GetParam());
    eraser.setTailleCurseur(8.0f);
    eraser.setDernierePosition(QPoint(20, 20));
    eraser.appliquer(QPoint(20, 20), layer);

    EXPECT_TRUE(isTransparentAt(layer.getImage(), QPoint(20, 20)));
    EXPECT_TRUE(isPaintedAt(layer.getImage(), QPoint(60, 60)));
}

INSTANTIATE_TEST_SUITE_P(
    SupportedEraserShapes,
    OutilGommeShapeTest,
    ::testing::Values(StrokeShape::Round, StrokeShape::Square, StrokeShape::Diamond));

TEST(OutilGommeShapeSpecificTest, SquareEraserClearsDiagonalPixelsThatRoundAndDiamondDoNotClear) {
    const QPoint click(20, 20);
    const QPoint diagonalSample(23, 23);

    outilgomme squareEraser;
    squareEraser.setShape(StrokeShape::Square);
    squareEraser.setTailleCurseur(8.0f);
    squareEraser.setDernierePosition(click);
    PixelLayer squareLayer(4, "Square", 80, 80);
    squareLayer.getImage().fill(QColor(255, 120, 0, 255));
    squareEraser.appliquer(click, squareLayer);
    EXPECT_TRUE(isTransparentAt(squareLayer.getImage(), diagonalSample));

    outilgomme roundEraser;
    roundEraser.setShape(StrokeShape::Round);
    roundEraser.setTailleCurseur(8.0f);
    roundEraser.setDernierePosition(click);
    PixelLayer roundLayer(5, "Round", 80, 80);
    roundLayer.getImage().fill(QColor(255, 120, 0, 255));
    roundEraser.appliquer(click, roundLayer);
    EXPECT_TRUE(isPaintedAt(roundLayer.getImage(), diagonalSample));

    outilgomme diamondEraser;
    diamondEraser.setShape(StrokeShape::Diamond);
    diamondEraser.setTailleCurseur(8.0f);
    diamondEraser.setDernierePosition(click);
    PixelLayer diamondLayer(6, "Diamond", 80, 80);
    diamondLayer.getImage().fill(QColor(255, 120, 0, 255));
    diamondEraser.appliquer(click, diamondLayer);
    EXPECT_TRUE(isPaintedAt(diamondLayer.getImage(), diagonalSample));
}

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
    QApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
