#include <gtest/gtest.h>

#include <QApplication>
#include <QCheckBox>
#include <QCoreApplication>
#include <QHostAddress>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSlider>
#include <QWidget>
#include <QWheelEvent>
#include <QtTest/QSignalSpy>
#include <QtTest/QTest>
#include <QtWebSockets/QWebSocket>
#include <QtWebSockets/QWebSocketServer>

#include <memory>

#include "editor/mainwindow/minimap.h"

#define private public
#include "editor/mainwindow.h"
#undef private

namespace {

bool signalReceived(QSignalSpy& spy, int timeoutMs = 2000)
{
    return spy.count() > 0 || spy.wait(timeoutMs);
}

struct ConnectedSockets {
    QWebSocketServer server{"mainwindow-test", QWebSocketServer::NonSecureMode};
    QWebSocket client;
    std::unique_ptr<QWebSocket> serverPeer;
    bool ready = false;

    ConnectedSockets()
    {
        const bool listening = server.listen(QHostAddress::LocalHost, 0);
        EXPECT_TRUE(listening);
        if (!listening) {
            return;
        }

        QSignalSpy connectedSpy(&client, &QWebSocket::connected);
        QSignalSpy newConnectionSpy(&server, &QWebSocketServer::newConnection);

        client.open(QUrl(QString("ws://127.0.0.1:%1").arg(server.serverPort())));

        const bool clientConnected = signalReceived(connectedSpy);
        const bool serverAccepted = signalReceived(newConnectionSpy);
        EXPECT_TRUE(clientConnected);
        EXPECT_TRUE(serverAccepted);

        if (!clientConnected || !serverAccepted) {
            return;
        }

        if (server.hasPendingConnections()) {
            serverPeer.reset(server.nextPendingConnection());
        }

        EXPECT_NE(serverPeer, nullptr);
        ready = (serverPeer != nullptr);
    }

    bool isReady() const
    {
        return ready;
    }

    ~ConnectedSockets()
    {
        client.close();
        if (serverPeer) {
            serverPeer->close();
        }
        server.close();
    }
};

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
    ConnectedSockets sockets;
    ASSERT_TRUE(sockets.isReady());

    MainWindow window(640, 480, 1, 1);
    window.setWs(&sockets.client);
    showReady(window);

    auto* layers = layerList(window);
    ASSERT_NE(layers, nullptr);
    ASSERT_EQ(window.layer_manager.getLayers().size(), 1);
    EXPECT_EQ(layers->count(), 1);

    EXPECT_TRUE(QMetaObject::invokeMethod(&window, "onAddPixelLayer", Qt::DirectConnection));
    qApp->processEvents();

    ASSERT_EQ(window.layer_manager.getLayers().size(), 2);
    ASSERT_EQ(layers->count(), 2);

    auto* createdPixelLayer = dynamic_cast<PixelLayer*>(window.layer_manager.getActiveLayer());
    ASSERT_NE(createdPixelLayer, nullptr);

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


TEST(MainWindowLayerUiTest, AddObjectLayerCreatesAnObjectLayerAndUpdatesTheUi)
{
    ConnectedSockets sockets;
    ASSERT_TRUE(sockets.isReady());

    MainWindow window(640, 480, 1, 1);
    window.setWs(&sockets.client);
    showReady(window);

    auto* layers = layerList(window);
    ASSERT_NE(layers, nullptr);
    ASSERT_EQ(window.layer_manager.getLayers().size(), 1);
    EXPECT_EQ(layers->count(), 1);

    EXPECT_TRUE(QMetaObject::invokeMethod(&window, "onAddObjectLayer", Qt::DirectConnection));
    qApp->processEvents();

    ASSERT_EQ(window.layer_manager.getLayers().size(), 2);
    ASSERT_EQ(layers->count(), 2);

    auto* createdObjectLayer = dynamic_cast<ObjectLayer*>(window.layer_manager.getActiveLayer());
    ASSERT_NE(createdObjectLayer, nullptr);
    EXPECT_EQ(createdObjectLayer->getType(), LayerType::Object);
}

TEST(MainWindowArchiveTest, ApplyArchiveDocumentRestoresArchiveStateWithoutClampingOrRenamingProject)
{
    ConnectedSockets sockets;
    ASSERT_TRUE(sockets.isReady());

    MainWindow source(80, 60, 1, 1);
    showReady(source);
    source.setProjectDisplayName(QStringLiteral("Archive Source"));

    auto* pixelLayer = dynamic_cast<PixelLayer*>(source.layer_manager.getActiveLayer());
    ASSERT_NE(pixelLayer, nullptr);

    QImage pixelImage(80, 60, QImage::Format_ARGB32);
    pixelImage.fill(Qt::transparent);
    const QColor markerColor(17, 34, 51, 255);
    pixelImage.setPixelColor(12, 8, markerColor);
    pixelLayer->setImage(pixelImage);
    source.layer_manager.setLayerOffset(pixelLayer->getId(), QPoint(3, 4));

    auto* objectLayer = source.layer_manager.createObjectLayer(&source.sprites, QStringLiteral("Objects"), 80, 60);
    ASSERT_NE(objectLayer, nullptr);
    source.layer_manager.setLayerOffset(objectLayer->getId(), QPoint(-6, 7));

    QImage customSprite(6, 4, QImage::Format_ARGB32);
    customSprite.fill(QColor(220, 40, 40, 255));
    ASSERT_TRUE(source.sprites.addSpriteImage(customSprite));
    ASSERT_TRUE(objectLayer->placeSpriteImageAt(customSprite, QPoint(-5, 12), 5, QStringLiteral("outside-left")));
    ASSERT_TRUE(objectLayer->placeSpriteImageAt(customSprite, QPoint(30, 20), 5, QStringLiteral("inside")));

    source.layer_manager.setActiveLayer(objectLayer->getId());

    const QJsonObject archive = source.buildArchiveDocument();

    MainWindow target(80, 60, 1, 1);
    target.setWs(&sockets.client);
    showReady(target);
    target.setProjectDisplayName(QStringLiteral("Imported Copy"));

    QString errorMessage;
    ASSERT_TRUE(target.applyArchiveDocument(archive, &errorMessage)) << errorMessage.toStdString();

    EXPECT_EQ(target.projectDisplayName(), QStringLiteral("Imported Copy"));
    ASSERT_EQ(target.layer_manager.getLayers().size(), 2);

    auto* importedPixelLayer = dynamic_cast<PixelLayer*>(target.layer_manager.getLayer(pixelLayer->getId()));
    ASSERT_NE(importedPixelLayer, nullptr);
    EXPECT_EQ(importedPixelLayer->getImage().pixelColor(12, 8), markerColor);
    EXPECT_EQ(importedPixelLayer->getOffset(), QPoint(3, 4));

    auto* importedObjectLayer = dynamic_cast<ObjectLayer*>(target.layer_manager.getLayer(objectLayer->getId()));
    ASSERT_NE(importedObjectLayer, nullptr);
    ASSERT_EQ(importedObjectLayer->getObjectCount(), 2);
    EXPECT_EQ(importedObjectLayer->getOffset(), QPoint(-6, 7));
    EXPECT_TRUE(target.sprites.containsSprite(customSprite));

    EXPECT_EQ(importedObjectLayer->getObjects().at(0).objectId, QStringLiteral("outside-left"));
    EXPECT_EQ(importedObjectLayer->getObjects().at(0).centre, QPoint(1, 5));
    EXPECT_EQ(importedObjectLayer->getObjects().at(0).centre + importedObjectLayer->getOffset(), QPoint(-5, 12));
    EXPECT_EQ(importedObjectLayer->getObjects().at(1).objectId, QStringLiteral("inside"));
    EXPECT_EQ(importedObjectLayer->getObjects().at(1).centre, QPoint(36, 13));
    EXPECT_EQ(importedObjectLayer->getObjects().at(1).centre + importedObjectLayer->getOffset(), QPoint(30, 20));

    ASSERT_NE(target.layer_manager.getActiveLayer(), nullptr);
    EXPECT_EQ(target.layer_manager.getActiveLayer()->getId(), objectLayer->getId());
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
