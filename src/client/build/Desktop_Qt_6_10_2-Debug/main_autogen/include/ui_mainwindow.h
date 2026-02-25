/********************************************************************************
** Form generated from reading UI file 'mainwindow.ui'
**
** Created by: Qt User Interface Compiler version 6.10.2
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_MAINWINDOW_H
#define UI_MAINWINDOW_H

#include <QtCore/QVariant>
#include <QtWidgets/QApplication>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSlider>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QWidget>

QT_BEGIN_NAMESPACE

class Ui_MainWindow
{
public:
    QWidget *centralwidget;
    QGroupBox *layerPanel;
    QGridLayout *gridLayout_2;
    QListWidget *layerList;
    QLabel *layerInfoLabel;
    QPushButton *btn_addLayer;
    QPushButton *btn_removeLayer;
    QWidget *minimapContainer;
    QWidget *widget;
    QHBoxLayout *horizontalLayout;
    QPushButton *btn_brosse;
    QPushButton *btn_gomme;
    QPushButton *btn_couleur;
    QSlider *sliderTaille;
    QLabel *sizeLabel;
    QMenuBar *menubar;
    QStatusBar *statusbar;

    void setupUi(QMainWindow *MainWindow)
    {
        if (MainWindow->objectName().isEmpty())
            MainWindow->setObjectName("MainWindow");
        MainWindow->resize(1000, 700);
        centralwidget = new QWidget(MainWindow);
        centralwidget->setObjectName("centralwidget");
        layerPanel = new QGroupBox(centralwidget);
        layerPanel->setObjectName("layerPanel");
        layerPanel->setGeometry(QRect(10, 40, 270, 329));
        gridLayout_2 = new QGridLayout(layerPanel);
        gridLayout_2->setObjectName("gridLayout_2");
        layerList = new QListWidget(layerPanel);
        layerList->setObjectName("layerList");
        layerList->setAlternatingRowColors(true);
        layerList->setSelectionMode(QAbstractItemView::SelectionMode::SingleSelection);

        gridLayout_2->addWidget(layerList, 0, 0, 1, 2);

        layerInfoLabel = new QLabel(layerPanel);
        layerInfoLabel->setObjectName("layerInfoLabel");
        layerInfoLabel->setAlignment(Qt::AlignmentFlag::AlignTop);
        layerInfoLabel->setWordWrap(true);

        gridLayout_2->addWidget(layerInfoLabel, 2, 0, 1, 2);

        btn_addLayer = new QPushButton(layerPanel);
        btn_addLayer->setObjectName("btn_addLayer");

        gridLayout_2->addWidget(btn_addLayer, 1, 0, 1, 1);

        btn_removeLayer = new QPushButton(layerPanel);
        btn_removeLayer->setObjectName("btn_removeLayer");

        gridLayout_2->addWidget(btn_removeLayer, 1, 1, 1, 1);

        minimapContainer = new QWidget(centralwidget);
        minimapContainer->setObjectName("minimapContainer");
        minimapContainer->setGeometry(QRect(20, 380, 251, 151));
        widget = new QWidget(centralwidget);
        widget->setObjectName("widget");
        widget->setGeometry(QRect(21, 16, 359, 20));
        horizontalLayout = new QHBoxLayout(widget);
        horizontalLayout->setObjectName("horizontalLayout");
        horizontalLayout->setContentsMargins(0, 0, 0, 0);
        btn_brosse = new QPushButton(widget);
        btn_brosse->setObjectName("btn_brosse");

        horizontalLayout->addWidget(btn_brosse);

        btn_gomme = new QPushButton(widget);
        btn_gomme->setObjectName("btn_gomme");

        horizontalLayout->addWidget(btn_gomme);

        btn_couleur = new QPushButton(widget);
        btn_couleur->setObjectName("btn_couleur");

        horizontalLayout->addWidget(btn_couleur);

        sliderTaille = new QSlider(widget);
        sliderTaille->setObjectName("sliderTaille");
        sliderTaille->setMinimum(1);
        sliderTaille->setMaximum(50);
        sliderTaille->setValue(5);
        sliderTaille->setOrientation(Qt::Orientation::Horizontal);

        horizontalLayout->addWidget(sliderTaille);

        sizeLabel = new QLabel(widget);
        sizeLabel->setObjectName("sizeLabel");

        horizontalLayout->addWidget(sizeLabel);

        MainWindow->setCentralWidget(centralwidget);
        menubar = new QMenuBar(MainWindow);
        menubar->setObjectName("menubar");
        menubar->setGeometry(QRect(0, 0, 1000, 17));
        MainWindow->setMenuBar(menubar);
        statusbar = new QStatusBar(MainWindow);
        statusbar->setObjectName("statusbar");
        MainWindow->setStatusBar(statusbar);

        retranslateUi(MainWindow);

        QMetaObject::connectSlotsByName(MainWindow);
    } // setupUi

    void retranslateUi(QMainWindow *MainWindow)
    {
        MainWindow->setWindowTitle(QCoreApplication::translate("MainWindow", "RPG Layer Editor", nullptr));
        layerPanel->setStyleSheet(QCoreApplication::translate("MainWindow", "QGroupBox {\n"
"    border: 1px solid #ccc;\n"
"    border-radius: 5px;\n"
"    margin-top: 10px;\n"
"    padding-top: 10px;\n"
"    font-weight: bold;\n"
"}\n"
"QGroupBox::title {\n"
"    subcontrol-origin: margin;\n"
"    subcontrol-position: top left;\n"
"    padding: 0 5px;\n"
"}", nullptr));
        layerPanel->setTitle(QCoreApplication::translate("MainWindow", "\360\237\223\232 Calques", nullptr));
        layerList->setStyleSheet(QCoreApplication::translate("MainWindow", "QListWidget {\n"
"    border: 1px solid #bbb;\n"
"    border-radius: 3px;\n"
"    background-color: #f9f9f9;\n"
"}\n"
"QListWidget::item:selected {\n"
"    background-color: #90c890;\n"
"    color: white;\n"
"}\n"
"QListWidget::item:hover {\n"
"    background-color: #5dade2;\n"
"}", nullptr));
        layerInfoLabel->setStyleSheet(QCoreApplication::translate("MainWindow", "QLabel {\n"
"    color: #555;\n"
"    font-size: 10px;\n"
"    background-color: #f0f0f0;\n"
"    border: 1px solid #ddd;\n"
"    border-radius: 3px;\n"
"    padding: 5px;\n"
"}", nullptr));
        layerInfoLabel->setText(QCoreApplication::translate("MainWindow", "Aucun calque s\303\251lectionn\303\251\n"
"\n"
"Cliquez sur un calque pour l'activer.\n"
"Cochez la case pour le rendre visible.", nullptr));
        btn_addLayer->setStyleSheet(QCoreApplication::translate("MainWindow", "QPushButton {\n"
"    background-color: #27ae60;\n"
"    color: white;\n"
"    border: none;\n"
"    border-radius: 3px;\n"
"    font-weight: bold;\n"
"    padding: 5px;\n"
"}\n"
"QPushButton:hover {\n"
"    background-color: #229954;\n"
"}\n"
"QPushButton:pressed {\n"
"    background-color: #1e8449;\n"
"}", nullptr));
        btn_addLayer->setText(QCoreApplication::translate("MainWindow", "\342\236\225 Ajouter", nullptr));
        btn_removeLayer->setStyleSheet(QCoreApplication::translate("MainWindow", "QPushButton {\n"
"    background-color: #e74c3c;\n"
"    color: white;\n"
"    border: none;\n"
"    border-radius: 3px;\n"
"    font-weight: bold;\n"
"    padding: 5px;\n"
"}\n"
"QPushButton:hover {\n"
"    background-color: #c0392b;\n"
"}\n"
"QPushButton:pressed {\n"
"    background-color: #a93226;\n"
"}", nullptr));
        btn_removeLayer->setText(QCoreApplication::translate("MainWindow", "\342\236\226 Supprimer", nullptr));
        btn_brosse->setText(QCoreApplication::translate("MainWindow", "\360\237\226\214\357\270\217 Brosse", nullptr));
        btn_gomme->setText(QCoreApplication::translate("MainWindow", "\360\237\227\221\357\270\217 Gomme", nullptr));
        btn_couleur->setText(QCoreApplication::translate("MainWindow", "\360\237\216\250 Couleur", nullptr));
        sizeLabel->setText(QCoreApplication::translate("MainWindow", "5 px", nullptr));
    } // retranslateUi

};

namespace Ui {
    class MainWindow: public Ui_MainWindow {};
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_MAINWINDOW_H
