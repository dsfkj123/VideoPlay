#include "widget.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    // 程序入口：创建主窗口并进入事件循环
    QApplication a(argc, argv);
    Widget w;
    w.show();
    return QApplication::exec();
}
