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
#include <QElapsedTimer>
#include <QThread>
#include <QEvent>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QWheelEvent>
#include <QScreen>
#include <QPainter>
#include <limits>
#include "MainWindow.h"
#include "UiLanguage.h"
#include "ui/PlayerStyle.h"
#include "ui/ExportDialog.h"
#include "ui/OverlayHud.h"
#include "ui/TimelineWidget.h"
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
class FirstShowProbe : public QObject {
public:
    explicit FirstShowProbe(VideoWidget *v): video(v) {}
    bool shown=false, hadFrame=false;
protected:
    bool eventFilter(QObject *,QEvent *event) override {
        if(event->type()==QEvent::Show && !shown){
            shown=true;
            hadFrame=video->hasImage();
        }
        return false;
    }
private:
    VideoWidget *video;
};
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
    {
        UiLanguage lang(app);
        MainWindow w(lang);
        auto *video=w.findChild<VideoWidget *>();
        CHECK(video && !video->hasImage());
        FirstShowProbe probe(video);
        w.installEventFilter(&probe);
        QElapsedTimer launch;launch.start();
        w.openFileAtStartup(QString::fromLocal8Bit(argv[1]));
        CHECK(!w.isVisible()); // no empty/white first window
        while(!w.isVisible() && launch.elapsed()<2500){
            QCoreApplication::processEvents();
            QThread::msleep(2);
        }
        CHECK(w.isVisible() && probe.shown && probe.hadFrame);
        CHECK(video->hasImage() && hasHudText(w,"Pause"));
        auto *exit=w.findChild<QToolButton *>("fullscreenExitButton");
        CHECK(exit && exit->isHidden() && exit->accessibleName()=="Exit Fullscreen");
        QMetaObject::invokeMethod(&w,"onToggleFullscreen",Qt::DirectConnection);
        QCoreApplication::processEvents();
        CHECK(w.isFullScreen() && exit->isHidden());
        auto moveGlobal=[&](QPoint global) {
            QMouseEvent event(QEvent::MouseMove,QPointF(w.mapFromGlobal(global)),QPointF(global),
                              Qt::NoButton,Qt::NoButton,Qt::NoModifier);
            QCoreApplication::sendEvent(&w,&event);
        };
        const QRect monitor=w.screen()->geometry();
        moveGlobal(monitor.topLeft()+QPoint(20,0));
        CHECK(exit->isVisible() && qAbs(exit->geometry().center().x()-(video->width()-1)/2)<=1);
        CHECK(exit->y()==28);
        moveGlobal(monitor.center());
        CHECK(exit->isHidden());
        auto *hud=w.findChild<OverlayHud *>();
        CHECK(hud && hud->isVisible());
        QMetaObject::invokeMethod(hud,"autoHideRequested",Qt::DirectConnection);
        CHECK(hud->isHidden() && exit->isHidden());
        CHECK(video->cursor().shape()==Qt::BlankCursor && w.cursor().shape()==Qt::BlankCursor);
        for(int i=0;i<50;++i) {
            moveGlobal(monitor.center()+QPoint((i%3)-1,(i%5)-2));
            CHECK(hud->isHidden() && video->cursor().shape()==Qt::BlankCursor);
        }
        for (int i=1;i<12;++i) {
            moveGlobal(monitor.center()+QPoint(i,0));
            CHECK(hud->isHidden());
        }
        moveGlobal(monitor.center()+QPoint(12,0));
        CHECK(hud->isVisible() && video->cursor().shape()!=Qt::BlankCursor);
        CHECK(w.cursor().shape()!=Qt::BlankCursor);
        moveGlobal(QPoint(monitor.center().x(),monitor.top()+95));
        CHECK(exit->isVisible());
        moveGlobal(QPoint(monitor.center().x(),monitor.top()+96));
        CHECK(exit->isHidden());
        moveGlobal(QPoint(monitor.center().x(),monitor.top()));
        CHECK(exit->isVisible());

        // Idle at the top must hide all three surfaces, including the exit.
        QMetaObject::invokeMethod(hud,"autoHideRequested",Qt::DirectConnection);
        CHECK(hud->isHidden() && exit->isHidden());
        moveGlobal(QPoint(monitor.center().x()+2,monitor.top()));
        CHECK(exit->isHidden() && hud->isHidden() && video->cursor().shape()==Qt::BlankCursor);
        moveGlobal(QPoint(monitor.center().x()+15,monitor.top()));
        CHECK(exit->isVisible() && hud->isVisible() && video->cursor().shape()!=Qt::BlankCursor);

        // Render the actual button on black: the disk is dark, the only light
        // pixels belong to the centered X, and no bright rim is allowed.
        QImage rendered(exit->size(),QImage::Format_ARGB32_Premultiplied);
        rendered.fill(Qt::black);
        { QPainter painter(&rendered); exit->render(&painter,QPoint(),QRegion(),QWidget::DrawChildren); }
        double sx=0,sy=0,total=0;
        for(int y=0;y<rendered.height();++y) for(int x=0;x<rendered.width();++x) {
            int value=qGray(rendered.pixel(x,y));
            if(x<10 || x>25 || y<10 || y>25) CHECK(value<=45);
            if(value>90) { sx+=x*value;sy+=y*value;total+=value; }
        }
        CHECK(total>0 && qAbs(sx/total-17.5)<0.4 && qAbs(sy/total-17.5)<0.4);
        QPoint center=exit->rect().center();
        QMouseEvent press(QEvent::MouseButtonPress,QPointF(center),QPointF(exit->mapToGlobal(center)),
                          Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
        QMouseEvent release(QEvent::MouseButtonRelease,QPointF(center),QPointF(exit->mapToGlobal(center)),
                            Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
        QCoreApplication::sendEvent(exit,&press);
        QCoreApplication::sendEvent(exit,&release);
        QCoreApplication::processEvents();
        CHECK(!w.isFullScreen() && exit->isHidden() && hasHudText(w,"Pause"));
        QMetaObject::invokeMethod(&w,"onToggleFullscreen",Qt::DirectConnection);
        QCoreApplication::processEvents();
        CHECK(w.isFullScreen());
        moveGlobal(monitor.center());
        QMetaObject::invokeMethod(hud,"autoHideRequested",Qt::DirectConnection);
        CHECK(hud->isHidden() && video->cursor().shape()==Qt::BlankCursor);
        QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QCoreApplication::sendEvent(&w,&escape);
        CHECK(!w.isFullScreen() && exit->isHidden() && hud->isVisible());
        CHECK(video->cursor().shape()!=Qt::BlankCursor && w.cursor().shape()!=Qt::BlankCursor);
        qInfo()<<"PASS: fullscreen top hover, mouse and keyboard exit, cursor hide/restore, 50 jitter events and 12px movement threshold";
        qInfo()<<"PASS: direct-file first show has video frame, startup"<<launch.elapsed()<<"ms";
        w.removeEventFilter(&probe);
        w.close();
    }
    {
        UiLanguage lang(app);
        MainWindow w(lang);
        w.openFileAtStartup(settings.filePath("missing-test.mp4"));
        CHECK(w.isVisible() && !w.findChild<VideoWidget *>()->hasImage());
        w.close();
    }
    if(argc>3){
        DecoderThread decoder;
        decoder.setAudioEnabled(false);
        QElapsedTimer launch;launch.start();
        QString error;
        CHECK(decoder.open(QString::fromLocal8Bit(argv[3]),&error));
        const auto openMs=launch.elapsed();
        decoder.startWithPreview();
        QImage image;double pts=0;
        while(!decoder.popFrameIfReady(std::numeric_limits<double>::infinity(),image,pts) &&
              launch.elapsed()<2500) QThread::msleep(2);
        CHECK(!image.isNull() && decoder.pausedState() && decoder.position()==0);
        qInfo()<<"PASS: real-file paused first frame"<<image.size()<<"open"<<openMs<<"ms total"<<launch.elapsed()<<"ms";
        decoder.closeMedia();
    }
    {
        UiLanguage lang(app);
        MainWindow w(lang);
        w.show();w.openFile(QString::fromLocal8Bit(argv[1]));
        QMetaObject::invokeMethod(&w,"onPlayPause",Qt::DirectConnection);
        QMetaObject::invokeMethod(&w,"onSeek",Qt::DirectConnection,Q_ARG(double,1.0));
        auto *video=w.findChild<VideoWidget *>();
        auto *time=w.findChild<QLabel *>("timeReadout");
        CHECK(video && time);
        auto waitFor=[&](const QString &expected) {
            QElapsedTimer t;t.start();
            while(t.elapsed()<2000){
                QCoreApplication::processEvents();
                if(time->text().startsWith(expected)){QThread::msleep(60);QCoreApplication::processEvents();return true;}
                QThread::msleep(3);
            }
            qWarning()<<"Expected"<<expected<<"got"<<time->text();return false;
        };
        auto key=[&](Qt::Key k) {
            QKeyEvent event(QEvent::KeyPress,k,Qt::ControlModifier);
            QCoreApplication::sendEvent(video,&event);
        };
        auto wheel=[&](int amount) {
            QPoint p=video->rect().center();
            QWheelEvent event(QPointF(p),QPointF(video->mapToGlobal(p)),QPoint(),QPoint(0,amount),Qt::NoButton,
                              Qt::ControlModifier,Qt::NoScrollPhase,false);
            QCoreApplication::sendEvent(video,&event);
        };
        CHECK(waitFor("00:01.000"));
        key(Qt::Key_Right);CHECK(waitFor("00:01.040"));
        key(Qt::Key_Left);CHECK(waitFor("00:01.000"));
        wheel(-120);CHECK(waitFor("00:01.040"));
        wheel(120);CHECK(waitFor("00:01.000"));
        wheel(-360);CHECK(waitFor("00:01.120"));
        wheel(-60);wheel(-60);CHECK(waitFor("00:01.160"));
        key(Qt::Key_Left);key(Qt::Key_Left);CHECK(waitFor("00:01.080"));
        CHECK(hasHudText(w,"Play"));
        qInfo()<<"PASS: Ctrl+wheel/arrow single-frame controls, queued and partial detents";
        w.close();
    }
    if(argc>2){
        DecoderThread d;d.setAudioEnabled(false);
        QString error;CHECK(d.open(QString::fromLocal8Bit(argv[2]),&error));
        d.startWithPreview();
        QImage frame;double base=0;
        QElapsedTimer t;t.start();
        while(!d.popFrameIfReady(std::numeric_limits<double>::infinity(),frame,base)&&t.elapsed()<2000)
            QThread::msleep(2);
        CHECK(!frame.isNull() && qAbs(base)<0.001);
        const double expected[]={0.08,0.12,0.16,0.20,0.28,0.32,0.36,0.40,0.48,0.52,
                                  0.48,0.40,0.36,0.32,0.28,0.20,0.16,0.12,0.08,0.0,0.0};
        quint64 done=0;double selected=0;
        QObject::connect(&d,&DecoderThread::frameStepCompleted,&app,
                         [&](quint64 id,double pts){done=id;selected=pts;});
        for(quint64 j=0;j<sizeof(expected)/sizeof(expected[0]);++j){
            d.requestFrameStep(base,j<10?1:-1,j+1);
            t.restart();
            while(done!=j+1 && t.elapsed()<2000){QCoreApplication::processEvents();QThread::msleep(2);}
            if(qAbs(selected-expected[j])>0.001)qWarning()<<"Frame"<<j<<"expected"<<expected[j]<<"got"<<selected;
            CHECK(done==j+1 && qAbs(selected-expected[j])<0.001);
            QImage image;double actual=0;
            CHECK(d.popFrameIfReady(std::numeric_limits<double>::infinity(),image,actual));
            CHECK(qAbs(actual-selected)<0.001 && !image.isNull());
            base=selected;
        }
        d.closeMedia();
        qInfo()<<"PASS: 21 VFR adjacent-frame steps including GOP boundaries";
    }
    {
        UiLanguage lang(app);
        MainWindow w(lang);
        w.show();
        auto *timeline = w.findChild<TimelineWidget *>();
        auto *scrub = w.findChild<HudScrub *>();
        auto *preview = w.findChild<QWidget *>("seekPreview");
        auto *image = w.findChild<QLabel *>("seekPreviewImage");
        auto *previewTime = w.findChild<QLabel *>("seekPreviewTime");
        auto *playTime = w.findChild<QLabel *>("timeReadout");
        CHECK(timeline && scrub && preview && image && previewTime && playTime);
        auto hover = [](QWidget *bar, int x) {
            const QPoint pos(x, bar->height() / 2);
            QMouseEvent event(QEvent::MouseMove, QPointF(pos), QPointF(bar->mapToGlobal(pos)),
                              Qt::NoButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(bar, &event);
        };
        auto hasPreview = [&](double seconds) {
            QElapsedTimer timer;
            timer.start();
            while (timer.elapsed() < 2000) {
                QCoreApplication::processEvents();
                if (preview->isVisible() && image->isVisible() && !image->pixmap().isNull() &&
                    previewTime->text() == formatTime(seconds))
                    return true;
                QThread::msleep(2);
            }
            return false;
        };
        hover(timeline, timeline->width() / 2);
        CHECK(preview->isHidden());
        w.openFile(QString::fromLocal8Bit(argv[1]));
        QMetaObject::invokeMethod(&w, "onStop", Qt::DirectConnection);
        QCoreApplication::processEvents();
        const QString pausedTime = playTime->text();
        hover(timeline, 5);
        CHECK(hasPreview(0.0));
        const QImage first = image->pixmap().toImage();
        hover(timeline, timeline->width() - 6);
        CHECK(hasPreview(4.0) && first != image->pixmap().toImage());
        CHECK(playTime->text() == pausedTime && hasHudText(w, "Play"));
        QEvent leave(QEvent::Leave);
        QCoreApplication::sendEvent(timeline, &leave);
        CHECK(preview->isHidden());
        hover(scrub, 7);
        CHECK(hasPreview(0.0));
        QMetaObject::invokeMethod(&w, "onToggleFullscreen", Qt::DirectConnection);
        QCoreApplication::processEvents();
        CHECK(preview->isHidden());
        hover(scrub, scrub->width() - 7);
        CHECK(hasPreview(4.0));
        scrub->hide();
        CHECK(preview->isHidden());
        QMetaObject::invokeMethod(&w, "onToggleFullscreen", Qt::DirectConnection);
        if (argc > 2) {
            w.openFile(QString::fromLocal8Bit(argv[2]));
            QCoreApplication::processEvents();
            hover(timeline, 5);
            CHECK(hasPreview(0.0));
            hover(timeline, timeline->width() - 6);
        }
        w.close();
        QCoreApplication::processEvents();
        CHECK(preview->isHidden());
        qInfo()<<"PASS: hover previews at both ends, windowed and fullscreen scrub bars,"
                 " unchanged playback position, and dismissal on leave, hide or file close";
    }
    qInfo()<<"PASS: English and Chinese resources, menu switching, translations, empty header, loaded media, persistent language, clip and playback state preserved.";
    return 0;
}
