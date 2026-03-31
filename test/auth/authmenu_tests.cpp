#include <gtest/gtest.h>

#include <QApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

#define private public
#include "auth/authmenu.h"
#undef private

namespace {

QLineEdit* pseudoField(AuthMenu& menu) {
    auto* widget = menu.findChild<QLineEdit*>("pseudo");
    EXPECT_NE(widget, nullptr);
    return widget;
}

QLineEdit* passwordField(AuthMenu& menu) {
    auto* widget = menu.findChild<QLineEdit*>("password");
    EXPECT_NE(widget, nullptr);
    return widget;
}

QLabel* pseudoConditionLabel(AuthMenu& menu) {
    auto* widget = menu.findChild<QLabel*>("label_condition");
    EXPECT_NE(widget, nullptr);
    return widget;
}

QLabel* passwordConditionLabel(AuthMenu& menu) {
    auto* widget = menu.findChild<QLabel*>("label_condition_2");
    EXPECT_NE(widget, nullptr);
    return widget;
}

QPushButton* loginButton(AuthMenu& menu) {
    auto* widget = menu.findChild<QPushButton*>("login");
    EXPECT_NE(widget, nullptr);
    return widget;
}

QPushButton* signupButton(AuthMenu& menu) {
    auto* widget = menu.findChild<QPushButton*>("signup");
    EXPECT_NE(widget, nullptr);
    return widget;
}

QString authMessage(const QString& type, const QJsonObject& payload = {}) {
    const QJsonObject root{{"type", type}, {"payload", payload}, {"requestId", 1}};
    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact));
}

} // namespace

TEST(AuthMenuInitializationTest, DisplaysAuthenticationRulesFromSpecification) {
    AuthMenu menu;

    ASSERT_NE(pseudoConditionLabel(menu), nullptr);
    ASSERT_NE(passwordConditionLabel(menu), nullptr);

    EXPECT_EQ(pseudoConditionLabel(menu)->text(),
              QString("doit comprendre entre 3 et 15 caractères (insensible à la casse)"));
    EXPECT_EQ(passwordConditionLabel(menu)->text(),
              QString("doit comprendre au moins 4 caractères"));
}

TEST(AuthMenuValidationTest, RejectsPseudonymShorterThanThreeCharacters) {
    AuthMenu menu;

    pseudoField(menu)->setText("ab");
    passwordField(menu)->setText("abcd");

    EXPECT_EQ(menu.check_condition(), 1);
    EXPECT_TRUE(pseudoConditionLabel(menu)->styleSheet().contains("red"));
    EXPECT_EQ(passwordConditionLabel(menu)->styleSheet(), QString(""));
}

TEST(AuthMenuValidationTest, RejectsPseudonymLongerThanFifteenCharacters) {
    AuthMenu menu;

    pseudoField(menu)->setText("abcdefghijklmnop");
    passwordField(menu)->setText("abcd");

    EXPECT_EQ(menu.check_condition(), 1);
    EXPECT_TRUE(pseudoConditionLabel(menu)->styleSheet().contains("red"));
}

TEST(AuthMenuValidationTest, AcceptsBoundaryLengthsAndNormalizesPseudonymCase) {
    AuthMenu menu;

    pseudoField(menu)->setText("AbC");
    passwordField(menu)->setText("abcd");
    EXPECT_EQ(menu.check_condition(), 0);
    EXPECT_EQ(menu.pseudo, QString("abc"));

    pseudoField(menu)->setText("AbCdEfGhIjKlMnO");
    passwordField(menu)->setText("abcd");
    EXPECT_EQ(menu.check_condition(), 0);
    EXPECT_EQ(menu.pseudo, QString("abcdefghijklmno"));
}

TEST(AuthMenuValidationTest, RejectsPasswordsShorterThanFourCharacters) {
    AuthMenu menu;

    pseudoField(menu)->setText("alice");
    passwordField(menu)->setText("123");

    EXPECT_EQ(menu.check_condition(), 2);
    EXPECT_TRUE(passwordConditionLabel(menu)->styleSheet().contains("red"));
}

TEST(AuthMenuButtonTest, LoginButtonUsesAuthenticationValidationRules) {
    AuthMenu menu;

    pseudoField(menu)->setText("ab");
    passwordField(menu)->setText("abcd");
    ASSERT_NE(loginButton(menu), nullptr);

    loginButton(menu)->click();

    EXPECT_EQ(menu.condition, 1);
    EXPECT_TRUE(pseudoConditionLabel(menu)->styleSheet().contains("red"));
}

TEST(AuthMenuButtonTest, SignupButtonUsesAuthenticationValidationRules) {
    AuthMenu menu;

    pseudoField(menu)->setText("abcdefghijklmnop");
    passwordField(menu)->setText("abcd");
    ASSERT_NE(signupButton(menu), nullptr);

    signupButton(menu)->click();

    EXPECT_EQ(menu.condition, 1);
    EXPECT_TRUE(pseudoConditionLabel(menu)->styleSheet().contains("red"));
}

TEST(AuthMenuServerFeedbackTest, DisplaysAuthenticationErrorsReturnedByServer) {
    AuthMenu menu;

    menu.onTextMessageReceived(authMessage("err.auth", {{"message", "Pseudo déjà utilisé"}}));

    EXPECT_EQ(pseudoConditionLabel(menu)->text(), QString("Erreur : Pseudo déjà utilisé"));
    EXPECT_EQ(passwordConditionLabel(menu)->text(), QString("Erreur : Pseudo déjà utilisé"));
    EXPECT_TRUE(pseudoConditionLabel(menu)->styleSheet().contains("red"));
    EXPECT_TRUE(passwordConditionLabel(menu)->styleSheet().contains("red"));
}

TEST(AuthMenuServerFeedbackTest, SuccessfulLoginHidesAuthenticationWindow) {
    auto menu = std::make_unique<AuthMenu>();
    menu->show();
    qApp->processEvents();

    menu->onTextMessageReceived(authMessage("res.auth.login_ok", {{"userId", 42}}));

    EXPECT_FALSE(menu->isVisible());
    EXPECT_EQ(pseudoConditionLabel(*menu)->text(), QString("Connexion réussie !"));
    EXPECT_TRUE(pseudoConditionLabel(*menu)->styleSheet().contains("green"));

    const auto projectWindows = menu->findChildren<QMainWindow*>(QString(), Qt::FindDirectChildrenOnly);
    ASSERT_EQ(projectWindows.size(), 1);

    auto* projectWindow = projectWindows.front();
    projectWindow->close();
    delete projectWindow;
    qApp->processEvents();

    menu->m_webSocket.abort();
    menu->m_webSocket.close();
    menu->close();
    menu.reset();
    qApp->processEvents();
}

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
    QApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
