#include <gtest/gtest.h>

#include <QApplication>
#include <QCheckBox>
#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSlider>
#include <QStatusBar>
#include <QToolButton>
#include <QWheelEvent>
#include <QtTest/QTest>

#define private public
#define protected public
#include "editor/mainwindow.h"
#undef protected
#undef private

namespace {

void showReady(MainWindow& window)
{
    window.resize(1280, 800);
    window.show();
    window.raise();
    window.activateWindow();
    qApp->processEvents();
    QTest::qWait(30);
    qApp->processEvents();
}

QPoint mapViewportPoint(const MainWindow& window, int dx = 80, int dy = 80)
{
    return QPoint(window.getOffsetX() + dx, window.getOffsetY() + dy);
}

QWheelEvent makeWheelEvent(const QPoint& localPos,
                           const QPoint& angleDelta,
                           Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    return QWheelEvent(
        QPointF(localPos),
        QPointF(localPos),
        QPoint(0, 0),
        angleDelta,
        Qt::NoButton,
        modifiers,
        Qt::NoScrollPhase,
        false
    );
}

void sendEditorKey(MainWindow& window, int key, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    QKeyEvent event(QEvent::KeyPress, key, modifiers);
    window.keyPressEvent(&event);
}

QCheckBox* visibilityCheckBoxForCurrentLayer(MainWindow& window)
{
    auto* list = window.ui->layerList;
    if (!list || !list->currentItem()) {
        return nullptr;
    }

    QWidget* rowWidget = list->itemWidget(list->currentItem());
    if (!rowWidget) {
        return nullptr;
    }

    return rowWidget->findChild<QCheckBox*>();
}

} // namespace

TEST(MainWindowInitializationTest, BuildsEditorNavigationWidgetsAndScaleIndicatorFromProjectDimensions) {
    MainWindow window(200, 100, 2, 5);
    showReady(window);

    ASSERT_NE(window.m_minimap, nullptr);
    ASSERT_NE(window.m_scaleIndicator, nullptr);
    ASSERT_NE(window.ui, nullptr);
    ASSERT_NE(window.ui->layerList, nullptr);
    ASSERT_NE(window.ui->btn_brosse, nullptr);
    ASSERT_NE(window.ui->btn_gomme, nullptr);
    ASSERT_NE(window.m_btnObjectSelection, nullptr);
    ASSERT_NE(window.m_btnLayerOffset, nullptr);

    EXPECT_EQ(window.layer_manager.getLayers().size(), 1);
    EXPECT_TRUE(window.ui->btn_brosse->isChecked());
    EXPECT_EQ(window.m_interactionMode, InteractionMode::Brush);
    EXPECT_TRUE(window.m_scaleIndicator->text().contains(QStringLiteral("Échelle : 2 m = 5 px")));
    EXPECT_TRUE(window.m_scaleIndicator->toolTip().contains(QStringLiteral("Carte : 200 × 100 px")));
    EXPECT_TRUE(window.m_scaleIndicator->toolTip().contains(QStringLiteral("80 × 40 m")));
}

TEST(MainWindowScaleTest, ToolSizeLabelAndTooltipExposeMetersInsteadOfOnlyInternalPixels) {
    MainWindow window(300, 200, 2, 5);
    showReady(window);

    ASSERT_NE(window.ui->sliderTaille, nullptr);
    ASSERT_NE(window.ui->sizeLabel, nullptr);

    window.ui->sliderTaille->setValue(25);
    qApp->processEvents();

    EXPECT_EQ(window.ui->sizeLabel->text(), QStringLiteral("10 m"));
    EXPECT_TRUE(window.ui->sliderTaille->toolTip().contains(QStringLiteral("10 m")));
    EXPECT_TRUE(window.ui->sliderTaille->toolTip().contains(QStringLiteral("25 px internes")));
    ASSERT_NE(window.toolManager.getActiveTool(), nullptr);
    EXPECT_FLOAT_EQ(window.toolManager.getActiveTool()->getTailleCurseur(), 25.0f);
}

TEST(MainWindowToolbarTest, BrushAndEraserButtonsSwitchModesAndOpacityControls) {
    MainWindow window(400, 300, 1, 1);
    showReady(window);

    ASSERT_NE(window.ui->btn_brosse, nullptr);
    ASSERT_NE(window.ui->btn_gomme, nullptr);
    ASSERT_NE(window.ui->sliderOpacite, nullptr);

    EXPECT_EQ(window.m_interactionMode, InteractionMode::Brush);
    EXPECT_TRUE(window.ui->btn_brosse->isChecked());
    EXPECT_TRUE(window.ui->sliderOpacite->isEnabled());

    QTest::mouseClick(window.ui->btn_gomme, Qt::LeftButton);
    qApp->processEvents();

    EXPECT_EQ(window.m_interactionMode, InteractionMode::Eraser);
    EXPECT_TRUE(window.ui->btn_gomme->isChecked());
    EXPECT_FALSE(window.ui->btn_brosse->isChecked());
    EXPECT_FALSE(window.ui->sliderOpacite->isEnabled());

    QTest::mouseClick(window.ui->btn_brosse, Qt::LeftButton);
    qApp->processEvents();

    EXPECT_EQ(window.m_interactionMode, InteractionMode::Brush);
    EXPECT_TRUE(window.ui->btn_brosse->isChecked());
    EXPECT_FALSE(window.ui->btn_gomme->isChecked());
    EXPECT_TRUE(window.ui->sliderOpacite->isEnabled());
}

TEST(MainWindowToolbarTest, SelectionAndLayerOffsetModesCanBeActivatedAndLayerOffsetResetWorks) {
    MainWindow window(500, 400, 1, 1);
    showReady(window);

    auto* objectLayer = window.layer_manager.createObjectLayer(&window.sprites, QStringLiteral("Objets"), window.getMapWidth(), window.getMapHeight());
    ASSERT_NE(objectLayer, nullptr);
    window.updateLayerDisplay();
    qApp->processEvents();

    ASSERT_NE(window.m_btnObjectSelection, nullptr);
    ASSERT_NE(window.m_btnLayerOffset, nullptr);
    ASSERT_NE(window.m_btnOffsetReset, nullptr);

    QTest::mouseClick(window.m_btnObjectSelection, Qt::LeftButton);
    qApp->processEvents();

    EXPECT_EQ(window.m_interactionMode, InteractionMode::ObjectSelection);
    ASSERT_NE(window.layer_manager.getActiveLayer(), nullptr);
    EXPECT_EQ(window.layer_manager.getActiveLayer()->getType(), LayerType::Object);
    EXPECT_TRUE(window.m_btnObjectSelection->isChecked());

    window.layer_manager.setLayerOffset(objectLayer->getId(), QPoint(13, -7));
    EXPECT_EQ(objectLayer->getOffset(), QPoint(13, -7));

    QTest::mouseClick(window.m_btnLayerOffset, Qt::LeftButton);
    qApp->processEvents();
    EXPECT_EQ(window.m_interactionMode, InteractionMode::LayerOffset);
    EXPECT_TRUE(window.m_btnLayerOffset->isChecked());

    QTest::mouseClick(window.m_btnOffsetReset, Qt::LeftButton);
    qApp->processEvents();
    EXPECT_EQ(objectLayer->getOffset(), QPoint(0, 0));
}

TEST(MainWindowNavigationTest, KeyboardNavigationSupportsArrowsAndZQSD) {
    MainWindow window(2000, 1500, 1, 1);
    showReady(window);

    window.centerOn(QPointF(300, 250));
    const QPointF initialCamera = window.getCamera();

    sendEditorKey(window, Qt::Key_Right);
    EXPECT_GT(window.getCamera().x(), initialCamera.x());

    const QPointF afterRight = window.getCamera();
    sendEditorKey(window, Qt::Key_Z);
    EXPECT_LT(window.getCamera().y(), afterRight.y());

    const QPointF afterZ = window.getCamera();
    sendEditorKey(window, Qt::Key_Q);
    EXPECT_LT(window.getCamera().x(), afterZ.x());

    const QPointF afterQ = window.getCamera();
    sendEditorKey(window, Qt::Key_Down);
    EXPECT_GT(window.getCamera().y(), afterQ.y());
}

TEST(MainWindowNavigationTest, MouseWheelZoomsMapAndControlWheelAdjustsToolSizeShortcut) {
    MainWindow window(2500, 1800, 1, 1);
    showReady(window);

    ASSERT_NE(window.ui->sliderTaille, nullptr);

    const QPoint wheelPos = mapViewportPoint(window);
    const double zoomBefore = window.getZoom();
    QWheelEvent zoomEvent = makeWheelEvent(wheelPos, QPoint(0, 120));
    window.wheelEvent(&zoomEvent);
    EXPECT_GT(window.getZoom(), zoomBefore);

    const int sizeBefore = window.ui->sliderTaille->value();
    QWheelEvent sizeEvent = makeWheelEvent(wheelPos, QPoint(0, 120), Qt::ControlModifier);
    window.wheelEvent(&sizeEvent);
    EXPECT_EQ(window.ui->sliderTaille->value(), sizeBefore + 10);
}

TEST(MainWindowNavigationTest, ClickingMinimapRecentersTheCamera) {
    MainWindow window(2200, 1600, 1, 1);
    showReady(window);

    ASSERT_NE(window.m_minimap, nullptr);

    window.centerOn(QPointF(120, 120));
    const QPointF cameraBefore = window.getCamera();

    const QPoint minimapTarget(window.m_minimap->width() * 3 / 4, window.m_minimap->height() * 3 / 4);
    QTest::mouseClick(window.m_minimap, Qt::LeftButton, Qt::NoModifier, minimapTarget);
    qApp->processEvents();

    EXPECT_GT(window.getCamera().x(), cameraBefore.x());
    EXPECT_GT(window.getCamera().y(), cameraBefore.y());
}

TEST(MainWindowLayersTest, AddRemoveAndVisibilityControlsManageTheLayerStack) {
    MainWindow window(600, 400, 1, 1);
    showReady(window);

    ASSERT_NE(window.ui->btn_addLayer, nullptr);
    ASSERT_NE(window.ui->btn_removeLayer, nullptr);
    ASSERT_NE(window.ui->layerList, nullptr);

    EXPECT_EQ(window.layer_manager.getLayers().size(), 1);
    EXPECT_EQ(window.ui->layerList->count(), 1);

    QTest::mouseClick(window.ui->btn_addLayer, Qt::LeftButton);
    qApp->processEvents();

    ASSERT_EQ(window.layer_manager.getLayers().size(), 2);
    ASSERT_EQ(window.ui->layerList->count(), 2);
    ASSERT_NE(window.layer_manager.getActiveLayer(), nullptr);
    const int activeLayerId = window.layer_manager.getActiveLayer()->getId();

    auto* visibilityCheckBox = visibilityCheckBoxForCurrentLayer(window);
    ASSERT_NE(visibilityCheckBox, nullptr);
    EXPECT_TRUE(window.layer_manager.getLayer(activeLayerId)->isVisible());

    QTest::mouseClick(visibilityCheckBox, Qt::LeftButton);
    qApp->processEvents();
    EXPECT_FALSE(window.layer_manager.getLayer(activeLayerId)->isVisible());

    QTest::mouseClick(window.ui->btn_removeLayer, Qt::LeftButton);
    qApp->processEvents();

    EXPECT_EQ(window.layer_manager.getLayers().size(), 1);
    EXPECT_EQ(window.ui->layerList->count(), 1);
}

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
    QApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
