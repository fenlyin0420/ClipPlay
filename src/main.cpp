#include <QApplication>
#include <QSettings>
#include "MainWindow.h"
#include "UiLanguage.h"
#include "ui/PlayerStyle.h"

namespace {

void migrateSettings()
{
    QSettings current;
    const auto marker = QStringLiteral("settings/importedPreviousVersion");
    if (current.value(marker, false).toBool())
        return;

    const QSettings previous(QStringLiteral("QtVideoPlayer"), QStringLiteral("QtVideoPlayer"));
    for (const QString &key : previous.allKeys()) {
        if (!current.contains(key))
            current.setValue(key, previous.value(key));
    }
    current.setValue(marker, true);
    current.sync();
}

}

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName("ClipPlay");
    QApplication::setApplicationName("ClipPlay");
    QApplication::setApplicationVersion("1.0.0");
    migrateSettings();
    UiLanguage language(app);
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/ClipPlay.png")));
    PlayerStyle::apply(app);

    MainWindow w(language);

    // 支持从文件管理器或命令行打开视频。
    const QStringList args = app.arguments().mid(1);
    if (!args.isEmpty())
        w.openFileAtStartup(args.first());
    else
        w.show();

    return app.exec();
}
