#include <QApplication>
#include <QAction>
#include <QCoreApplication>
#include <QDir>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QPushButton>
#include <QSettings>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QToolButton>
#include <QTranslator>
#include <QFile>
#include <QDebug>
#include "MainWindow.h"
#include "UiLanguage.h"
#include "ui/PlayerStyle.h"
#include "ui/ExportDialog.h"
#include "ui/OverlayHud.h"
#include "ui/VideoWidget.h"
#define CHECK(x) do { if (!(x)) { qCritical() << "FAIL" << __LINE__ << #x; return 1; } } while(false)
static QMenu *submenu(QMenu *menu, const QString &name) {
    if (!menu) return nullptr;
    for (auto *a : menu->actions()) if (a->text() == name) return a->menu();
    return nullptr;
}
static QMenu *top(MainWindow &w, const QString &name) {
    for (auto *a : w.menuBar()->actions()) if (a->text() == name) return a->menu();
    return nullptr;
}
static QAction *action(QMenu *menu, const QString &name) {
    if (!menu) return nullptr;
    for (auto *a : menu->actions()) if (a->text() == name) return a;
    return nullptr;
}
static bool hasHudText(MainWindow &w,const QString &name) {
    auto *hud=w.findChild<OverlayHud *>();
    for(auto *b:hud->findChildren<QToolButton *>()) if(b->accessibleName()==name) return true;
    return false;
}
int main(int argc,char **argv){
    QApplication app(argc,argv);
    QTemporaryDir settings;
    CHECK(settings.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,settings.path());
    app.setOrganizationName("ClipPlayTest");
    app.setApplicationName("Localization");
    QSettings().setValue("appearance/language","zh");
    PlayerStyle::apply(app);
    {
        UiLanguage lang(app);
        CHECK(lang.current()==UiLanguage::Language::Chinese);
        CHECK(app.applicationDisplayName()==QStringLiteral("\u526a\u64ad"));
        QTranslator en, zh;
        CHECK(en.load(":/i18n/clipplay_en.qm"));
        CHECK(zh.load(":/qt/translations/qtbase_zh_CN.qm"));
        CHECK(!zh.translate("QPlatformTheme","Cancel").isEmpty() || !zh.translate("QDialogButtonBox","Cancel").isEmpty());
        CHECK(en.translate("MainWindow","\u6587\u4ef6(&F)")=="&File");
        CHECK(en.translate("MainWindow","%n \u4e2a\u7247\u6bb5",nullptr,1)=="%n clip");
        CHECK(en.translate("MainWindow","%n \u4e2a\u7247\u6bb5",nullptr,2)=="%n clips");
        MainWindow w(lang);w.show();QCoreApplication::processEvents();
        auto *title=w.findChild<QLabel *>("mediaTitle");
        auto *details=w.findChild<QLabel *>("mediaDetails");
        auto *table=w.findChild<QTableWidget *>();
        CHECK(title && details && table);
        CHECK(title->isHidden() && details->isHidden() && title->text().isEmpty() && details->text().isEmpty());
        CHECK(w.windowTitle()==QStringLiteral("\u526a\u64ad"));
        auto *english=action(submenu(top(w,QStringLiteral("\u89c6\u56fe(&V)")),QStringLiteral("\u8bed\u8a00")),"English");
        CHECK(english);
        english->trigger();QCoreApplication::processEvents();
        CHECK(w.windowTitle()=="ClipPlay");
        CHECK(w.menuBar()->actions().size()==5);
        CHECK(top(w,"&File") && top(w,"&Playback") && top(w,"&View"));
        CHECK(action(submenu(top(w,"&View"),"Language"),"English")->isChecked());
        CHECK(title->isHidden() && details->isHidden());
        CHECK(table->horizontalHeaderItem(1)->text()=="In");
        CHECK(hasHudText(w,"Play"));
        CHECK(QSettings().value("appearance/language").toString()=="en");
        { ExportDialog exportDialog; CHECK(exportDialog.windowTitle()=="Export Clips"); }
        CHECK(argc>=2);
        w.openFile(QString::fromLocal8Bit(argv[1]));QCoreApplication::processEvents();
        CHECK(!title->isHidden() && !details->isHidden());
        CHECK(w.windowTitle().endsWith("ClipPlay") && w.windowTitle().startsWith("fixture.mp4"));
        CHECK(hasHudText(w,"Pause"));
        QMetaObject::invokeMethod(&w,"onPlayPause",Qt::DirectConnection);
        CHECK(hasHudText(w,"Play"));
        QMetaObject::invokeMethod(&w,"onSeek",Qt::DirectConnection,Q_ARG(double,1.0));
        QMetaObject::invokeMethod(&w,"onMarkIn",Qt::DirectConnection);
        QMetaObject::invokeMethod(&w,"onSeek",Qt::DirectConnection,Q_ARG(double,2.0));
        QMetaObject::invokeMethod(&w,"onMarkOut",Qt::DirectConnection);
        CHECK(table->rowCount()==1);
        const auto clipIn=table->item(0,1)->text();
        auto *chinese=action(submenu(top(w,"&View"),"Language"),QStringLiteral("\u7b80\u4f53\u4e2d\u6587"));
        CHECK(chinese);
        chinese->trigger();QCoreApplication::processEvents();
        CHECK(w.windowTitle().endsWith(QStringLiteral("\u526a\u64ad")));
        CHECK(w.menuBar()->actions().size()==5 && table->rowCount()==1 && table->item(0,1)->text()==clipIn);
        CHECK(!title->isHidden() && !details->isHidden());
        CHECK(table->horizontalHeaderItem(1)->text()==QStringLiteral("\u5165\u70b9"));
        CHECK(hasHudText(w,QStringLiteral("\u64ad\u653e")));
        { ExportDialog d; CHECK(d.windowTitle()==QStringLiteral("\u5bfc\u51fa\u7247\u6bb5")); }
        CHECK(QSettings().value("appearance/language").toString()=="zh");
        lang.setLanguage(UiLanguage::Language::English);
        CHECK(table->rowCount()==1 && table->item(0,1)->text()==clipIn && hasHudText(w,"Play"));
        CHECK(w.windowTitle().endsWith("ClipPlay"));
        w.close();
    }
    {
        UiLanguage lang(app);
        CHECK(lang.current()==UiLanguage::Language::English);
        MainWindow w(lang);w.show();QCoreApplication::processEvents();
        CHECK(w.windowTitle()=="ClipPlay" && top(w,"&File"));
        CHECK(w.findChild<QLabel *>("mediaTitle")->isHidden());
    }
    qInfo()<<"PASS: English and Chinese resources, menu switching, translations, empty header, loaded media, persistent language, clip and playback state preserved.";
    return 0;
}
