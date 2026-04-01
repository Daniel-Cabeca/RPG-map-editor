#include <gtest/gtest.h>

#include <QApplication>
#include <QPoint>

#include <memory>

#include "editor/layers/layer.h"
#include "editor/tools/outil.h"
#include "editor/tools/outilbrosse.h"
#include "editor/tools/outilgomme.h"
#include "editor/tools/toolmanager.h"

namespace {

class ExternalToolDouble final : public outil {
public:
    void appliquer(const QPoint&, Layer&) override {}

    float getTailleCurseur() const override
    {
        return taille_curseur;
    }

    void setTailleCurseur(float newTailleCurseur) override
    {
        taille_curseur = newTailleCurseur;
    }

    void updateTailleCurseur(float add_to) override
    {
        taille_curseur += add_to;
    }
};

} // namespace

TEST(ToolManagerInitializationTest, ConstructionCreatesBrushAndEraserToolsAndSelectsBrushByDefault) {
    ToolManager manager;

    ASSERT_EQ(manager.getTools().size(), 2);
    ASSERT_NE(manager.getTools().at(0), nullptr);
    ASSERT_NE(manager.getTools().at(1), nullptr);

    EXPECT_NE(dynamic_cast<outilbrosse*>(manager.getTools().at(0)), nullptr);
    EXPECT_NE(dynamic_cast<outilgomme*>(manager.getTools().at(1)), nullptr);

    EXPECT_EQ(manager.getActiveTool(), manager.getTools().at(0));
    EXPECT_EQ(manager.getActiveToolIndex(), 0);
}

TEST(ToolManagerSelectionTest, SelectingAManagedToolUpdatesTheActivePointerAndItsIndex) {
    ToolManager manager;

    outil* eraser = manager.getTools().at(1);
    ASSERT_NE(dynamic_cast<outilgomme*>(eraser), nullptr);

    manager.setActiveTool(eraser);

    EXPECT_EQ(manager.getActiveTool(), eraser);
    EXPECT_EQ(manager.getActiveToolIndex(), 1);

    manager.setActiveTool(manager.getTools().at(0));
    EXPECT_NE(dynamic_cast<outilbrosse*>(manager.getActiveTool()), nullptr);
    EXPECT_EQ(manager.getActiveToolIndex(), 0);
}

TEST(ToolManagerSelectionTest, NullSelectionIsIgnoredAndKeepsThePreviouslyActiveTool) {
    ToolManager manager;
    outil* initialTool = manager.getActiveTool();

    manager.setActiveTool(nullptr);

    EXPECT_EQ(manager.getActiveTool(), initialTool);
    EXPECT_EQ(manager.getActiveToolIndex(), 0);
}

TEST(ToolManagerSelectionTest, UnmanagedToolPointersAreRejectedToKeepToolbarSelectionConsistent) {
    ToolManager manager;
    manager.setActiveTool(manager.getTools().at(1));

    outil* managedEraser = manager.getActiveTool();
    ExternalToolDouble externalTool;

    manager.setActiveTool(&externalTool);

    EXPECT_EQ(manager.getActiveTool(), managedEraser);
    EXPECT_EQ(manager.getActiveToolIndex(), 1);
}

TEST(ToolManagerStateTest, ManagedToolsListRemainsStableWhenChangingTheActiveTool) {
    ToolManager manager;

    const QList<outil*>& tools = manager.getTools();
    ASSERT_EQ(tools.size(), 2);

    outil* brush = tools.at(0);
    outil* eraser = tools.at(1);

    manager.setActiveTool(eraser);
    manager.setActiveTool(brush);

    ASSERT_EQ(manager.getTools().size(), 2);
    EXPECT_EQ(manager.getTools().at(0), brush);
    EXPECT_EQ(manager.getTools().at(1), eraser);
}

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
    QApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
