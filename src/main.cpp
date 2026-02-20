#include "authmenu.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    AuthMenu w;
    w.show();
    return a.exec();

}
