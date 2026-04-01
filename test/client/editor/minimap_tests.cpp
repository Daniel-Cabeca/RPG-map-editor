#include <gtest/gtest.h>

#include <QApplication>
#include <QColor>
#include <QImage>
#include <QMouseEvent>
#include <QPainter>
#include <QPoint>
#include <QPointF>
#include <QtGlobal>
#include <QtTest/QTest>

#include "editor/layers/layermanager.h"
#include "editor/minimap.h"
#include "editor/mainwindow.h"

namespace {

class MinimapHarness final : public Minimap {
public:
    using Minimap::Minimap;
};

void showReady(QWidget& widget)
{
    widget.show();
    qApp->processEvents();
    QTest::qWait(30);
    qApp->processEvents();
}

void sendLeftDragMove(QWidget& widget, const QPointF& localPos)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QMouseEvent moveEvent(QEvent::MouseMove,
                          localPos,
                          localPos,
                          localPos,
                          Qt::NoButton,
                          Qt::LeftButton,
                          Qt::NoModifier);
#else
    QMouseEvent moveEvent(QEvent::MouseMove,
                          localPos,
                          Qt::NoButton,
                          Qt::LeftButton,
                          Qt::NoModifier);
#endif
    QApplication::sendEvent(&widget, &moveEvent);
}

QImage renderWidget(QWidget& widget)
{
    QImage image(widget.size(), QImage::Format_ARGB32);
    image.fill(Qt::transparent);

    QPainter painter(&image);
    widget.render(&painter);
    return image;
}

} // namespace

TEST(MinimapNavigationTest, LeftClickTranslatesMinimapCoordinatesIntoWorldCoordinatesForCentering) {
    LayerManager manager(100, 80);
    MainWindow mainWindow(100, 80);
    mainWindow.resize(50, 40);

    MinimapHarness minimap(&manager, &mainWindow);
    minimap.resize(100, 80);
    showReady(minimap);

    QTest::mouseClick(&minimap, Qt::LeftButton, Qt::NoModifier, QPoint(42, 19));

    EXPECT_EQ(mainWindow.centerOnCallCount(), 1);
    EXPECT_EQ(mainWindow.lastCenteredOn(), QPointF(42.0, 19.0));
}

TEST(MinimapNavigationTest, MouseDragWithLeftButtonHeldKeepsNavigatingContinuously) {
    LayerManager manager(120, 90);
    MainWindow mainWindow(120, 90);
    mainWindow.resize(60, 40);

    MinimapHarness minimap(&manager, &mainWindow);
    minimap.resize(120, 90);
    showReady(minimap);

    sendLeftDragMove(minimap, QPointF(75.0, 18.0));

    EXPECT_EQ(mainWindow.centerOnCallCount(), 1);
    EXPECT_EQ(mainWindow.lastCenteredOn(), QPointF(75.0, 18.0));
}

TEST(MinimapRenderingTest, RenderingDrawsOnlyVisibleLayersAndAppliesTheirVisualOffsets) {
    LayerManager manager(40, 40);
    MainWindow mainWindow(40, 40);
    mainWindow.resize(4, 4);
    mainWindow.setViewportOffsets(0, 0);
    mainWindow.setZoom(10.0);
    mainWindow.setCamera(QPointF(0.0, 0.0));

    PixelLayer* visibleLayer = manager.createPixelLayer("Visible");
    ASSERT_NE(visibleLayer, nullptr);
    visibleLayer->getImage().setPixelColor(5, 6, QColor(255, 0, 0, 255));
    manager.setLayerOffset(visibleLayer->getId(), QPoint(10, 7));

    PixelLayer* hiddenLayer = manager.createPixelLayer("Hidden");
    ASSERT_NE(hiddenLayer, nullptr);
    hiddenLayer->getImage().setPixelColor(15, 13, QColor(0, 255, 0, 255));
    manager.toggleLayerVisibility(hiddenLayer->getId());

    MinimapHarness minimap(&manager, &mainWindow);
    minimap.resize(40, 40);
    showReady(minimap);

    const QImage rendered = renderWidget(minimap);
    const QColor shiftedVisiblePixel = rendered.pixelColor(QPoint(15, 13));
    const QColor originalLocationPixel = rendered.pixelColor(QPoint(5, 6));

    EXPECT_GT(shiftedVisiblePixel.red(), 200);
    EXPECT_LT(shiftedVisiblePixel.green(), 80);
    EXPECT_LT(shiftedVisiblePixel.blue(), 80);
    EXPECT_GT(shiftedVisiblePixel.alpha(), 0);

    EXPECT_NE(originalLocationPixel, QColor(255, 0, 0, 255));
    EXPECT_NE(originalLocationPixel, QColor(0, 255, 0, 255));
}

TEST(MinimapRenderingTest, PaintEventDrawsTheVisibleViewportFrameOnTopOfTheMapPreview) {
    LayerManager manager(100, 100);
    MainWindow mainWindow(100, 100);
    mainWindow.resize(50, 30);
    mainWindow.setViewportOffsets(0, 0);
    mainWindow.setZoom(1.0);
    mainWindow.setCamera(QPointF(20.0, 25.0));

    MinimapHarness minimap(&manager, &mainWindow);
    minimap.resize(100, 100);
    showReady(minimap);

    const QImage rendered = renderWidget(minimap);
    const QColor viewportBorderPixel = rendered.pixelColor(QPoint(40, 25));

    EXPECT_GT(viewportBorderPixel.red(), 180);
    EXPECT_GT(viewportBorderPixel.green(), 150);
    EXPECT_LT(viewportBorderPixel.blue(), 140);
}

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
    QApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
