#include <gtest/gtest.h>

#include <QApplication>
#include <QColor>
#include <QPoint>

#include <memory>

#include "editor/layers/layer.h"
#include "editor/tools/outil.h"

namespace {

class ToolContractDouble final : public outil {
public:
    explicit ToolContractDouble(bool* destroyedFlag = nullptr)
        : destroyedFlag_(destroyedFlag)
    {
    }

    ~ToolContractDouble() override
    {
        if (destroyedFlag_) {
            *destroyedFlag_ = true;
        }
    }

    void appliquer(const QPoint& point, Layer& couche_actuelle) override
    {
        segmentStartUsedByApply_ = derniere_position;
        lastAppliedPoint_ = point;
        appliedLayerId_ = couche_actuelle.getId();

        if (couche_actuelle.getImage().valid(point)) {
            couche_actuelle.getImage().setPixelColor(point, QColor(20, 130, 240, 255));
        }

        derniere_position = point;
    }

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

    QPoint storedPosition() const
    {
        return derniere_position;
    }

    QPoint segmentStartUsedByApply() const
    {
        return segmentStartUsedByApply_;
    }

    QPoint lastAppliedPoint() const
    {
        return lastAppliedPoint_;
    }

    int appliedLayerId() const
    {
        return appliedLayerId_;
    }

private:
    bool* destroyedFlag_ = nullptr;
    QPoint segmentStartUsedByApply_;
    QPoint lastAppliedPoint_;
    int appliedLayerId_ = -1;
};

} // namespace

TEST(OutilInitializationTest, BaseConstructorProvidesMinimalCursorSizeAndNeutralInitialPosition) {
    ToolContractDouble tool;

    EXPECT_FLOAT_EQ(tool.getTailleCurseur(), 1.0f);
    EXPECT_EQ(tool.storedPosition(), QPoint(0, 0));
}

TEST(OutilContractTest, CursorSizeRemainsAdjustableThroughTheSharedInterfaceUsedByEditorTools) {
    std::unique_ptr<outil> tool = std::make_unique<ToolContractDouble>();

    EXPECT_FLOAT_EQ(tool->getTailleCurseur(), 1.0f);

    tool->setTailleCurseur(6.5f);
    EXPECT_FLOAT_EQ(tool->getTailleCurseur(), 6.5f);

    tool->updateTailleCurseur(-2.0f);
    EXPECT_FLOAT_EQ(tool->getTailleCurseur(), 4.5f);
}

TEST(OutilContractTest, LastPositionCanBeSeededAndThenReusedToSupportContinuousMouseDrivenActions) {
    ToolContractDouble tool;
    Layer activeLayer(3, "Active", 20, 20);

    tool.setDernierePosition(QPoint(4, 7));
    tool.appliquer(QPoint(12, 14), activeLayer);

    EXPECT_EQ(tool.segmentStartUsedByApply(), QPoint(4, 7));
    EXPECT_EQ(tool.lastAppliedPoint(), QPoint(12, 14));
    EXPECT_EQ(tool.storedPosition(), QPoint(12, 14));

    tool.appliquer(QPoint(15, 16), activeLayer);
    EXPECT_EQ(tool.segmentStartUsedByApply(), QPoint(12, 14));
    EXPECT_EQ(tool.storedPosition(), QPoint(15, 16));
}

TEST(OutilContractTest, ApplyingThroughTheBaseInterfaceTargetsOnlyTheLayerSelectedByTheCaller) {
    ToolContractDouble concreteTool;
    outil& polymorphicTool = concreteTool;

    Layer selectedLayer(11, "Selected", 30, 30);
    Layer otherLayer(12, "Other", 30, 30);

    polymorphicTool.setDernierePosition(QPoint(1, 1));
    polymorphicTool.appliquer(QPoint(9, 9), selectedLayer);

    EXPECT_EQ(concreteTool.appliedLayerId(), 11);
    EXPECT_EQ(selectedLayer.getImage().pixelColor(9, 9), QColor(20, 130, 240, 255));
    EXPECT_EQ(otherLayer.getImage().pixelColor(9, 9).alpha(), 0);
}

TEST(OutilContractTest, VirtualDestructorAllowsConcreteToolsToBeDeletedSafelyViaBasePointer) {
    bool destroyed = false;

    outil* tool = new ToolContractDouble(&destroyed);
    delete tool;

    EXPECT_TRUE(destroyed);
}

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
    QApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
