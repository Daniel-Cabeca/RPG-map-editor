/********************************************************************************
** Form generated from reading UI file 'project_window.ui'
**
** Created by: Qt User Interface Compiler version 6.10.2
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_PROJECT_WINDOW_H
#define UI_PROJECT_WINDOW_H

#include <QtCore/QVariant>
#include <QtWidgets/QApplication>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QWidget>

QT_BEGIN_NAMESPACE

class Ui_GestionProjets
{
public:
    QWidget *centralwidget;
    QPushButton *btn_pcreate;
    QListWidget *listProjects;
    QPushButton *btn_pdelete;
    QMenuBar *menubar;
    QStatusBar *statusbar;

    void setupUi(QMainWindow *GestionProjets)
    {
        if (GestionProjets->objectName().isEmpty())
            GestionProjets->setObjectName("GestionProjets");
        GestionProjets->resize(815, 595);
        centralwidget = new QWidget(GestionProjets);
        centralwidget->setObjectName("centralwidget");
        btn_pcreate = new QPushButton(centralwidget);
        btn_pcreate->setObjectName("btn_pcreate");
        btn_pcreate->setGeometry(QRect(0, 0, 121, 26));
        listProjects = new QListWidget(centralwidget);
        listProjects->setObjectName("listProjects");
        listProjects->setGeometry(QRect(550, 0, 256, 192));
        btn_pdelete = new QPushButton(centralwidget);
        btn_pdelete->setObjectName("btn_pdelete");
        btn_pdelete->setGeometry(QRect(710, 190, 94, 26));
        GestionProjets->setCentralWidget(centralwidget);
        menubar = new QMenuBar(GestionProjets);
        menubar->setObjectName("menubar");
        menubar->setGeometry(QRect(0, 0, 815, 23));
        GestionProjets->setMenuBar(menubar);
        statusbar = new QStatusBar(GestionProjets);
        statusbar->setObjectName("statusbar");
        GestionProjets->setStatusBar(statusbar);

        retranslateUi(GestionProjets);

        QMetaObject::connectSlotsByName(GestionProjets);
    } // setupUi

    void retranslateUi(QMainWindow *GestionProjets)
    {
        GestionProjets->setWindowTitle(QCoreApplication::translate("GestionProjets", "MainWindow", nullptr));
        btn_pcreate->setText(QCoreApplication::translate("GestionProjets", "Create Project", nullptr));
        btn_pdelete->setText(QCoreApplication::translate("GestionProjets", "Delete", nullptr));
    } // retranslateUi

};

namespace Ui {
    class GestionProjets: public Ui_GestionProjets {};
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_PROJECT_WINDOW_H
