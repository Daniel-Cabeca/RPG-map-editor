#include <gtest/gtest.h>

#include <QApplication>
#include <QCheckBox>
#include <QCoreApplication>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSlider>
#include <QWidget>
#include <QWheelEvent>
#include <QtTest/QTest>

#include "editor/minimap.h"

#define private public
#include "editor/mainwindow.h"
#undef private

namespace {

void showReady(MainWindow& window)
{
    window.resize(1280, 900);
    window.show();
    qApp->processEvents();
    QTest::qWait(20);
    qApp->processEvents();
}

QListWidget* layerList(MainWindow& window)
{
    auto* widget = window.findChild<QListWidget*>(QStringLiteral("layerList"));
    EXPECT_NE(widget, nullptr);
    return widget;
}

QSlider* toolSizeSlider(MainWindow& window)
{
    auto* widget = window.findChild<QSlider*>(QStringLiteral("sliderTaille"));
    EXPECT_NE(widget, nullptr);
    return widget;
}

QLabel* toolSizeLabel(MainWindow& window)
{
    auto* widget = window.findChild<QLabel*>(QStringLiteral("sizeLabel"));
    EXPECT_NE(widget, nullptr);
    return widget;
}

QWidget* minimapContainer(MainWindow& window)
{
    auto* widget = window.findChild<QWidget*>(QStringLiteral("minimapContainer"));
    EXPECT_NE(widget, nullptr);
    return widget;
}

QCheckBox* visibilityCheckBoxForLayerId(MainWindow& window, int layerId)
{
    auto* list = layerList(window);
    if (!list) {
        return nullptr;
    }

    for (int row = 0; row < list->count(); ++row) {
        auto* item = list->item(row);
        if (!item || item->data(Qt::UserRole).toInt() != layerId) {
            continue;
        }

        auto* rowWidget = list->itemWidget(item);
        if (!rowWidget) {
            return nullptr;
        }

        return rowWidget->findChild<QCheckBox*>();
    }

    return nullptr;
}

} // namespace

TEST(MainWindowStructureTest, ConstructorBuildsEditorScaffoldRequiredForPhaseThree)
{
    MainWindow window(1000, 800, 2, 5);
    showReady(window);

    auto* layers = layerList(window);
    ASSERT_NE(layers, nullptr);
    EXPECT_EQ(layers->count(), 1);

    EXPECT_NE(window.m_minimap, nullptr);
    auto* minimapHost = minimapContainer(window);
    ASSERT_NE(minimapHost, nullptr);
    EXPECT_EQ(window.m_minimap->parentWidget(), minimapHost);

    ASSERT_NE(window.m_scaleIndicator, nullptr);
    EXPECT_TRUE(window.m_scaleIndicator->text().contains(QStringLiteral("Échelle : 2 m = 5 px")));
    EXPECT_TRUE(window.m_scaleIndicator->toolTip().contains(QStringLiteral("Carte : 1000 × 800 px")));

    auto* sizeLabel = toolSizeLabel(window);
    ASSERT_NE(sizeLabel, nullptr);
    EXPECT_EQ(sizeLabel->text(), QStringLiteral("2 m"));

    EXPECT_NE(window.m_btnObjectSelection, nullptr);
    EXPECT_NE(window.m_btnLayerOffset, nullptr);
    EXPECT_NE(window.m_btnShapes, nullptr);
    EXPECT_NE(window.m_btnOffsetReset, nullptr);
}

TEST(MainWindowToolingTest, ToolSizeLabelAndTooltipStayExpressedInMeters)
{
    MainWindow window(900, 700, 3, 2);
    showReady(window);

    auto* slider = toolSizeSlider(window);
    auto* sizeLabel = toolSizeLabel(window);
    ASSERT_NE(slider, nullptr);
    ASSERT_NE(sizeLabel, nullptr);

    slider->setValue(4);
    qApp->processEvents();
    EXPECT_EQ(sizeLabel->text(), QStringLiteral("6 m"));
    EXPECT_TRUE(slider->toolTip().contains(QStringLiteral("6 m")));

    slider->setValue(1);
    qApp->processEvents();
    EXPECT_EQ(sizeLabel->text(), QStringLiteral("1.5 m"));
    EXPECT_TRUE(slider->toolTip().contains(QStringLiteral("1.5 m")));
}

TEST(MainWindowLayerUiTest, AddRemoveVisibilityAndOffsetResetStaySynchronizedWithLayerManager)
{
    MainWindow window(640, 480, 1, 1);
    showReady(window);

    auto* layers = layerList(window);
    ASSERT_NE(layers, nullptr);
    ASSERT_EQ(window.layer_manager.getLayers().size(), 1);
    EXPECT_EQ(layers->count(), 1);

    QMetaObject::invokeMethod(&window, "onAddLayer", Qt::DirectConnection);
    qApp->processEvents();

    ASSERT_EQ(window.layer_manager.getLayers().size(), 2);
    ASSERT_EQ(layers->count(), 2);

    auto* activeLayer = window.layer_manager.getActiveLayer();
    ASSERT_NE(activeLayer, nullptr);
    const int activeLayerId = activeLayer->getId();

    auto* visibleCheckBox = visibilityCheckBoxForLayerId(window, activeLayerId);
    ASSERT_NE(visibleCheckBox, nullptr);
    ASSERT_TRUE(window.layer_manager.getLayer(activeLayerId)->isVisible());

    visibleCheckBox->setChecked(false);
    qApp->processEvents();
    EXPECT_FALSE(window.layer_manager.getLayer(activeLayerId)->isVisible());

    visibleCheckBox->setChecked(true);
    qApp->processEvents();
    EXPECT_TRUE(window.layer_manager.getLayer(activeLayerId)->isVisible());

    window.layer_manager.setLayerOffset(activeLayerId, QPoint(14, -9));
    EXPECT_EQ(window.layer_manager.getLayer(activeLayerId)->getOffset(), QPoint(14, -9));

    QMetaObject::invokeMethod(&window, "onLayerOffsetReset", Qt::DirectConnection);
    qApp->processEvents();
    EXPECT_EQ(window.layer_manager.getLayer(activeLayerId)->getOffset(), QPoint(0, 0));

    for (int row = 0; row < layers->count(); ++row) {
        auto* item = layers->item(row);
        if (item && item->data(Qt::UserRole).toInt() == activeLayerId) {
            layers->setCurrentRow(row);
            break;
        }
    }
    QMetaObject::invokeMethod(&window, "onRemoveLayer", Qt::DirectConnection);
    qApp->processEvents();
    EXPECT_EQ(window.layer_manager.getLayers().size(), 1);
    EXPECT_EQ(layers->count(), 1);
}

TEST(MainWindowNavigationTest, KeyboardNavigationAndWheelZoomUpdateViewportState)
{
    MainWindow window(1200, 900, 1, 1);
    showReady(window);

    const QPointF originalCamera = window.getCamera();
    QTest::keyClick(&window, Qt::Key_Right);
    qApp->processEvents();
    EXPECT_GT(window.getCamera().x(), originalCamera.x());

    const double zoomBefore = window.getZoom();
    const QPointF zoomPoint(window.getOffsetX() + 120, window.getOffsetY() + 120);
    QWheelEvent zoomInEvent(
        zoomPoint,
        zoomPoint,
        QPoint(),
        QPoint(0, 120),
        Qt::NoButton,
        Qt::NoModifier,
        Qt::NoScrollPhase,
        false
    );
    QCoreApplication::sendEvent(&window, &zoomInEvent);
    qApp->processEvents();
    EXPECT_GT(window.getZoom(), zoomBefore);

    auto* slider = toolSizeSlider(window);
    ASSERT_NE(slider, nullptr);
    const int toolSizeBefore = slider->value();
    QWheelEvent resizeToolEvent(
        zoomPoint,
        zoomPoint,
        QPoint(),
        QPoint(0, 120),
        Qt::NoButton,
        Qt::ControlModifier,
        Qt::NoScrollPhase,
        false
    );
    QCoreApplication::sendEvent(&window, &resizeToolEvent);
    qApp->processEvents();
    EXPECT_GT(slider->value(), toolSizeBefore);
}

int main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
    QApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
