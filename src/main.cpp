#include <QApplication>
#include "MainWindow.h"
#include "ui/PlayerStyle.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName("QtVideoPlayer");
    QApplication::setApplicationName("QtVideoPlayer");
    QApplication::setApplicationVersion("1.0.0");
    QApplication::setApplicationDisplayName("Qt 视频播放器");
    PlayerStyle::apply(app);

    MainWindow w;
    w.show();

    // 支持命令行直接打开文件：VideoPlayer.exe path\to\video.mp4
    const QStringList args = app.arguments().mid(1);
    if (!args.isEmpty())
        w.openFile(args.first());

    return app.exec();
}
