#include <gtest/gtest.h>

#include <QApplication>
#include <QColor>
#include <QImage>
#include <QPoint>

#include "editor/layers/pixelLayer.h"
#include "editor/tools/outilbrosse.h"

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

TEST(OutilBrosseInitializationTest, BrushStartsWithSpecFriendlyDefaultsForPixelDrawing) {
    outilbrosse brush;

    EXPECT_FLOAT_EQ(brush.getTailleCurseur(), 5.0f);
    EXPECT_EQ(brush.getCouleur(), QColor(Qt::black));
    EXPECT_FLOAT_EQ(brush.getOpacity(), 1.0f);
    EXPECT_EQ(brush.getShape(), StrokeShape::Round);
}

TEST(OutilBrosseStyleTest, ChangingColorKeepsPreviouslySelectedOpacityAndChangingOpacityIsClamped) {
    outilbrosse brush;

    brush.setOpacity(0.35f);
    EXPECT_NEAR(brush.getOpacity(), 0.35f, 0.01f);

    brush.setCouleur(QColor(210, 120, 35));
    EXPECT_EQ(brush.getCouleur().red(), 210);
    EXPECT_EQ(brush.getCouleur().green(), 120);
    EXPECT_EQ(brush.getCouleur().blue(), 35);
    EXPECT_NEAR(brush.getOpacity(), 0.35f, 0.01f);

    brush.setOpacity(-2.0f);
    EXPECT_FLOAT_EQ(brush.getOpacity(), 0.0f);

    brush.setOpacity(5.0f);
    EXPECT_FLOAT_EQ(brush.getOpacity(), 1.0f);
}

TEST(OutilBrosseSizeTest, CursorSizeCanBeSetAndAdjustedIncrementally) {
    outilbrosse brush;

    brush.setTailleCurseur(11.0f);
    EXPECT_FLOAT_EQ(brush.getTailleCurseur(), 11.0f);

    brush.updateTailleCurseur(-3.5f);
    EXPECT_FLOAT_EQ(brush.getTailleCurseur(), 7.5f);

    brush.updateTailleCurseur(2.0f);
    EXPECT_FLOAT_EQ(brush.getTailleCurseur(), 9.5f);
}

TEST(OutilBrossePixelBrushTest, SingleClickPaintsTheTargetPixelWithTheSelectedColorOpacityAndSize) {
    PixelLayer layer(1, "Pixels", 90, 90);
    outilbrosse brush;

    brush.setCouleur(QColor(20, 130, 240));
    brush.setOpacity(0.5f);
    brush.setTailleCurseur(9.0f);
    brush.setDernierePosition(QPoint(40, 40));

    brush.appliquer(QPoint(40, 40), layer);

    const QColor center = layer.getImage().pixelColor(40, 40);
    expectColorNear(center, QColor(20, 130, 240, 128));
    EXPECT_TRUE(isTransparentAt(layer.getImage(), QPoint(10, 10)));
}

TEST(OutilBrossePixelBrushTest, SuccessiveApplicationsCreateAContinuousStrokeAndReuseTheUpdatedLastPosition) {
    PixelLayer layer(2, "Pixels", 100, 100);
    outilbrosse brush;

    brush.setCouleur(QColor(220, 70, 70));
    brush.setOpacity(1.0f);
    brush.setTailleCurseur(6.0f);

    brush.setDernierePosition(QPoint(10, 10));
    brush.appliquer(QPoint(10, 50), layer);
    brush.appliquer(QPoint(50, 50), layer);

    EXPECT_TRUE(isPaintedAt(layer.getImage(), QPoint(10, 10)));
    EXPECT_TRUE(isPaintedAt(layer.getImage(), QPoint(10, 30)));
    EXPECT_TRUE(isPaintedAt(layer.getImage(), QPoint(30, 50)));
    EXPECT_TRUE(isPaintedAt(layer.getImage(), QPoint(50, 50)));

    EXPECT_TRUE(isTransparentAt(layer.getImage(), QPoint(30, 30)));
}

class OutilBrosseShapeTest : public ::testing::TestWithParam<StrokeShape> {
};

TEST_P(OutilBrosseShapeTest, EverySupportedBrushShapePaintsAtTheClickLocation) {
    PixelLayer layer(3, "Pixels", 80, 80);
    outilbrosse brush;

    brush.setShape(GetParam());
    brush.setCouleur(QColor(90, 180, 75));
    brush.setTailleCurseur(8.0f);
    brush.setDernierePosition(QPoint(20, 20));

    brush.appliquer(QPoint(20, 20), layer);

    EXPECT_TRUE(isPaintedAt(layer.getImage(), QPoint(20, 20)));
    EXPECT_TRUE(isTransparentAt(layer.getImage(), QPoint(60, 60)));
}

INSTANTIATE_TEST_SUITE_P(
    SupportedBrushShapes,
    OutilBrosseShapeTest,
    ::testing::Values(StrokeShape::Round, StrokeShape::Square, StrokeShape::Diamond));

TEST(OutilBrosseShapeSpecificTest, SquareBrushCoversDiagonalPixelsThatRoundAndDiamondDoNotCover) {
    const QPoint click(20, 20);
    const QPoint diagonalSample(23, 23);

    outilbrosse squareBrush;
    squareBrush.setShape(StrokeShape::Square);
    squareBrush.setTailleCurseur(8.0f);
    squareBrush.setDernierePosition(click);
    PixelLayer squareLayer(4, "Square", 80, 80);
    squareBrush.appliquer(click, squareLayer);
    EXPECT_TRUE(isPaintedAt(squareLayer.getImage(), diagonalSample));

    outilbrosse roundBrush;
    roundBrush.setShape(StrokeShape::Round);
    roundBrush.setTailleCurseur(8.0f);
    roundBrush.setDernierePosition(click);
    PixelLayer roundLayer(5, "Round", 80, 80);
    roundBrush.appliquer(click, roundLayer);
    EXPECT_TRUE(isTransparentAt(roundLayer.getImage(), diagonalSample));

    outilbrosse diamondBrush;
    diamondBrush.setShape(StrokeShape::Diamond);
    diamondBrush.setTailleCurseur(8.0f);
    diamondBrush.setDernierePosition(click);
    PixelLayer diamondLayer(6, "Diamond", 80, 80);
    diamondBrush.appliquer(click, diamondLayer);
    EXPECT_TRUE(isTransparentAt(diamondLayer.getImage(), diagonalSample));
}

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
    QApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
