#include <gtest/gtest.h>

#include <QApplication>
#include <QElapsedTimer>
#include <QImage>
#include <QListView>
#include <QPushButton>
#include <QStandardItemModel>
#include <QtTest/QSignalSpy>
#include <QtTest/QTest>

#define private public
#include "editor/assets/sprite_window.h"
#undef private

namespace {

QListView* spriteListView(sprite_window& window) {
    auto* widget = window.findChild<QListView*>();
    EXPECT_NE(widget, nullptr);
    return widget;
}

QPushButton* addSpriteButton(sprite_window& window) {
    const auto buttons = window.findChildren<QPushButton*>();
    for (auto* button : buttons) {
        if (button->text() == QStringLiteral("Ajouter un Sprite")) {
            return button;
        }
    }
    ADD_FAILURE() << "Add sprite button not found";
    return nullptr;
}

QImage makeSprite(QRgb color = qRgba(30, 144, 255, 255), const QSize& size = QSize(18, 18)) {
    QImage image(size, QImage::Format_ARGB32);
    image.fill(color);
    return image;
}

bool waitForSignalCount(QSignalSpy& spy, int expectedCount, int timeoutMs = 1000) {
    QElapsedTimer timer;
    timer.start();

    while (spy.count() < expectedCount && timer.elapsed() < timeoutMs) {
        qApp->processEvents();
        spy.wait(20);
    }

    return spy.count() >= expectedCount;
}

QPoint itemCenter(sprite_window& window, int row) {
    auto* view = spriteListView(window);
    EXPECT_NE(view, nullptr);
    auto* itemModel = qobject_cast<QStandardItemModel*>(view->model());
    EXPECT_NE(itemModel, nullptr);

    const QModelIndex index = itemModel->index(row, 0);
    EXPECT_TRUE(index.isValid());

    view->scrollTo(index);
    qApp->processEvents();
    return view->visualRect(index).center();
}

void showReady(sprite_window& window) {
    window.resize(260, 260);
    window.show();
    qApp->processEvents();
    QTest::qWait(30);
    qApp->processEvents();
}

} // namespace

TEST(SpriteWindowContentTest, ShowsDefaultSpriteLibraryEntriesWhenSpritesAreAdded) {
    sprite_window window;
    showReady(window);

    auto* view = spriteListView(window);
    ASSERT_NE(view, nullptr);
    auto* itemModel = qobject_cast<QStandardItemModel*>(view->model());
    ASSERT_NE(itemModel, nullptr);
    EXPECT_EQ(itemModel->rowCount(), 0);

    window.add_sprite(makeSprite(qRgba(255, 0, 0, 255)));
    window.add_sprite(makeSprite(qRgba(0, 255, 0, 255)));
    window.add_sprite(QImage());

    EXPECT_EQ(itemModel->rowCount(), 2);
    EXPECT_TRUE(itemModel->item(0)->data(Qt::DecorationRole).canConvert<QIcon>());
    EXPECT_TRUE(itemModel->item(0)->data(Qt::UserRole + 1).canConvert<QImage>());
}

TEST(SpriteWindowContentTest, ClearSpritesRemovesAllDisplayedSprites) {
    sprite_window window;
    showReady(window);

    window.add_sprite(makeSprite());
    window.add_sprite(makeSprite(qRgba(200, 120, 30, 255)));

    auto* view = spriteListView(window);
    ASSERT_NE(view, nullptr);
    auto* itemModel = qobject_cast<QStandardItemModel*>(view->model());
    ASSERT_NE(itemModel, nullptr);
    ASSERT_EQ(itemModel->rowCount(), 2);

    window.clear_sprites();

    EXPECT_EQ(itemModel->rowCount(), 0);
    EXPECT_FALSE(window.isSpriteSelected(0));
}

TEST(SpriteWindowSelectionTest, ProgrammaticSelectionSupportsChoosingOneOrSeveralSprites) {
    sprite_window window;
    showReady(window);

    window.add_sprite(makeSprite(qRgba(255, 0, 0, 255)));
    window.add_sprite(makeSprite(qRgba(0, 255, 0, 255)));
    window.add_sprite(makeSprite(qRgba(0, 0, 255, 255)));

    window.setSpriteSelected(1, true);
    EXPECT_TRUE(window.isSpriteSelected(1));
    EXPECT_FALSE(window.isSpriteSelected(0));

    window.setSelectedSprites({0, 2});
    EXPECT_TRUE(window.isSpriteSelected(0));
    EXPECT_FALSE(window.isSpriteSelected(1));
    EXPECT_TRUE(window.isSpriteSelected(2));
}

TEST(SpriteWindowSelectionTest, ClickingSpriteTogglesItsSelectionAndEmitsSignal) {
    sprite_window window;
    showReady(window);
    window.add_sprite(makeSprite());
    window.add_sprite(makeSprite(qRgba(120, 90, 210, 255)));

    QSignalSpy toggledSpy(&window, &sprite_window::spriteToggled);

    auto* view = spriteListView(window);
    ASSERT_NE(view, nullptr);

    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, itemCenter(window, 0));
    ASSERT_TRUE(waitForSignalCount(toggledSpy, 1));
    EXPECT_TRUE(window.isSpriteSelected(0));
    EXPECT_EQ(toggledSpy.at(0).at(0).toInt(), 0);
    EXPECT_TRUE(toggledSpy.at(0).at(1).toBool());

    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, itemCenter(window, 0));
    ASSERT_TRUE(waitForSignalCount(toggledSpy, 2));
    EXPECT_FALSE(window.isSpriteSelected(0));
    EXPECT_EQ(toggledSpy.at(1).at(0).toInt(), 0);
    EXPECT_FALSE(toggledSpy.at(1).at(1).toBool());
}

TEST(SpriteWindowSelectionTest, ClickingDifferentSpritesBuildsMultipleSelectionForObjectBrushChoices) {
    sprite_window window;
    showReady(window);
    window.add_sprite(makeSprite(qRgba(255, 0, 0, 255)));
    window.add_sprite(makeSprite(qRgba(0, 255, 0, 255)));
    window.add_sprite(makeSprite(qRgba(0, 0, 255, 255)));

    QSignalSpy toggledSpy(&window, &sprite_window::spriteToggled);
    auto* view = spriteListView(window);
    ASSERT_NE(view, nullptr);

    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, itemCenter(window, 0));
    ASSERT_TRUE(waitForSignalCount(toggledSpy, 1));
    QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, itemCenter(window, 2));
    ASSERT_TRUE(waitForSignalCount(toggledSpy, 2));

    EXPECT_TRUE(window.isSpriteSelected(0));
    EXPECT_FALSE(window.isSpriteSelected(1));
    EXPECT_TRUE(window.isSpriteSelected(2));
    EXPECT_EQ(toggledSpy.at(1).at(0).toInt(), 2);
    EXPECT_TRUE(toggledSpy.at(1).at(1).toBool());
}

TEST(SpriteWindowInteractionTest, ViewDoubleClickSignalActivatesSpriteAndKeepsItSelected) {
    sprite_window window;
    showReady(window);
    window.add_sprite(makeSprite());
    window.add_sprite(makeSprite(qRgba(50, 205, 50, 255)));

    QSignalSpy doubleClickedSpy(&window, &sprite_window::spriteDoubleClicked);

    auto* view = spriteListView(window);
    ASSERT_NE(view, nullptr);

    const QModelIndex index = view->model()->index(1, 0);
    ASSERT_TRUE(index.isValid());

    const bool invoked = QMetaObject::invokeMethod(
        view,
        "doubleClicked",
        Qt::DirectConnection,
        Q_ARG(QModelIndex, index)
    );
    ASSERT_TRUE(invoked);

    ASSERT_TRUE(waitForSignalCount(doubleClickedSpy, 1));
    EXPECT_TRUE(window.isSpriteSelected(1));
    EXPECT_EQ(doubleClickedSpy.at(0).at(0).toInt(), 1);
}

TEST(SpriteWindowInteractionTest, AddSpriteButtonRequestsCustomSpriteImport) {
    sprite_window window;
    showReady(window);

    QSignalSpy addRequestedSpy(&window, &sprite_window::addSpriteRequested);
    auto* button = addSpriteButton(window);
    ASSERT_NE(button, nullptr);

    QTest::mouseClick(button, Qt::LeftButton);

    ASSERT_TRUE(waitForSignalCount(addRequestedSpy, 1));
}

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
    QApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
