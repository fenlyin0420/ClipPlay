#pragma once
#include <QList>
#include <QTimer>
#include "Segment.h"
#include "platform/AudioSink.h"
#include "platform/PlaybackWindow.h"
#include "ffmpeg/DecoderThread.h"
#include "ffmpeg/AudioRing.h"
#include "ffmpeg/SegmentExporter.h"

class VideoWidget;
class TimelineWidget;
class OverlayHud;
class SeekPreview;
class QPushButton;
class QStackedWidget;
class QTableWidget;
class QLabel;
class QAction;
class QMenu;
class QProgressBar;
class QDockWidget;
class QVBoxLayout;
class QDragLeaveEvent;
class QToolButton;
class UiLanguage;

// 主窗口（剪辑软件风格深色界面）：
// 中央 = 视频预览；底部 = 宽幅时间线；右侧 dock = 片段标记与导出面板。
class MainWindow : public PlaybackWindow
{
    Q_OBJECT
public:
    explicit MainWindow(UiLanguage &language, QWidget *parent = nullptr);
    ~MainWindow() override;

    void openFile(const QString &path);
    void openFileAtStartup(const QString &path);

protected:
    void closeEvent(QCloseEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragLeaveEvent(QDragLeaveEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void onOpen();
    void onPlayPause();
    void onStop();
    void onSeek(double pts);
    void onSeekOffset(double delta);
    void onRateChanged(double rate);
    void onVolumeChanged(int value);
    void onMuteToggled(bool muted);
    void onFrameStep(int direction);
    void onToggleFullscreen();
    void onPlaybackEnded();
    void onMediaError(const QString &msg);
    void onTick();
    void onMarkIn();
    void onMarkOut(); // 设出点后立即添加片段
    void onClearMarks();
    void onSegmentLocate();
    void onSegmentDelete();
    void onExport(bool selectedOnly);
    void onExportProgress(int segIndex, int total, double frac);
    void onExportLog(const QString &line);
    void onExportFinished(bool ok, const QString &message);
    void onSetFfmpegPath();
    void onAbout();
    void onShortcuts();
    void onSegmentDoubleClicked(int row, int column);
    // 时间线交互
    void onTimelineScrub(double seconds);
    void onTimelineSegmentChanged(int index, double start, double end);
    void onTimelineSegmentSelected(int index);
    void onTimelinePendingChanged(double inPoint, double outPoint);
    void onTimelineSegmentDoubleClicked(int index);

private:
    void doPlay();
    void doPause();
    void doStop();
    void cancelFrameSteps();
    void dispatchFrameStep(double basePts);
    bool loadMedia(const QString &path, bool playImmediately = true);
    void finishStartup();
    void closeMedia();
    void updateUiForMedia();
    void updateMediaLabels();
    void rebuildMenus();
    void retranslateUi();
    void setPlayingUi(bool playing);
    void setPanelsVisible(bool visible);
    void positionFullscreenHud();
    void updateFullscreenExit(const QPoint &globalPos);
    void processFullscreenPointer(const QPoint &globalPos);
    void hideFullscreenControls();
    void wakeFullscreenControls(const QPoint &globalPos);
    void restoreFullscreenCursor();
    void setLoop(bool loop);
    void setSegmentsVisible(bool visible);
    void rebuildRecentMenu();
    void rememberFile(const QString &path);
    void rebuildSegmentTable();
    void updateSegmentActions();
    void updateSegmentRow(int row);
    void refreshMarkLabel();
    void syncTimelineFromModel();
    QList<Segment> segmentsForExport(bool selectedOnly) const;
    void startExportInternal(const QList<Segment> &segs);

    UiLanguage &m_language;
    // ---- UI ----
    VideoWidget *m_video = nullptr;
    TimelineWidget *m_timeline = nullptr;
    OverlayHud *m_hud = nullptr;
    SeekPreview *m_seekPreview = nullptr;
    QVBoxLayout *m_viewerLayout = nullptr;
    QWidget *m_header = nullptr;
    QWidget *m_timelinePanel = nullptr;
    QDockWidget *m_segDock = nullptr;
    QLabel *m_mediaTitle = nullptr;
    QLabel *m_mediaDetails = nullptr;
    QLabel *m_panelTitle = nullptr;
    QToolButton *m_panelToggle = nullptr;
    QToolButton *m_fullscreenExit = nullptr;
    QTimer *m_fullscreenExitTimer = nullptr;
    QProgressBar *m_progress = nullptr;
    QMenu *m_recentMenu = nullptr;
    QStackedWidget *m_segmentPages = nullptr;
    QWidget *m_emptySegments = nullptr;
    QLabel *m_segmentCount = nullptr;
    QPushButton *m_markInBtn = nullptr;
    QPushButton *m_markOutBtn = nullptr;
    QPushButton *m_clearMarksBtn = nullptr;
    QPushButton *m_exportSelBtn = nullptr;
    QPushButton *m_exportAllBtn = nullptr;
    QAction *m_locateAction = nullptr;
    QAction *m_deleteAction = nullptr;
    QLabel *m_markLabel = nullptr;
    QTableWidget *m_segTable = nullptr;

    QAction *m_playAction = nullptr;
    QAction *m_loopAction = nullptr;
    QAction *m_fullscreenAction = nullptr;
    QAction *m_segmentsAction = nullptr;
    QList<QAction *> m_mediaActions;
    QList<QAction *> m_openActions;
    QList<QAction *> m_exportSelectedActions;
    QList<QAction *> m_exportAllActions;

    // ---- 核心组件 ----
    DecoderThread m_decoder;
    AudioRing m_ring;
    AudioSink m_sink;
    SegmentExporter m_exporter;
    QTimer *m_tickTimer = nullptr;

    // ---- 状态 ----
    QString m_currentFile;
    double m_duration = 0.0;
    double m_fps = 25.0;
    double m_rate = 1.0;
    int m_volume = 80;
    bool m_muted = false;
    bool m_loop = false;
    bool m_isFullscreen = false;
    bool m_fullscreenControlsHidden = false;
    QPoint m_fullscreenPointerPos;
    QPoint m_fullscreenActivityPos;
    QPoint m_fullscreenHideAnchor;
    bool m_videoClickWasPlaying = false;
    bool m_showSegments = true;
    bool m_startupPending = false;
    quint64 m_nextFrameStepId = 0;
    quint64 m_activeFrameStepId = 0;
    int m_pendingFrameSteps = 0;
    int m_frameWheelRemainder = 0;
    QImage m_lastFrame;
    double m_lastFramePts = 0.0;

    QList<Segment> m_segments;
    double m_pendingIn = -1.0;
    double m_pendingOut = -1.0;
};
