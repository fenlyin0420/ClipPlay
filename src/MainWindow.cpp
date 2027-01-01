#include "MainWindow.h"
#include "ui/PlayerStyle.h"
#include "ui/VideoWidget.h"
#include "ui/TimelineWidget.h"
#include "ui/OverlayHud.h"
#include "ui/ExportDialog.h"
#include "ffmpeg/FfmpegPath.h"

#include <QAction>
#include <QMenu>
#include <QMenuBar>
#include <QStatusBar>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>
#include <QLabel>
#include <QPushButton>
#include <QToolButton>
#include <QTableWidget>
#include <QHeaderView>
#include <QStackedWidget>
#include <QItemSelectionModel>
#include <QProgressBar>
#include <QDockWidget>
#include <QFileDialog>
#include <QMessageBox>
#include <QTimer>
#include <QSettings>
#include <QSignalBlocker>
#include <QCloseEvent>
#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QKeyEvent>
#include <QFileInfo>
#include <QUrl>
#include <QEvent>
#include <QElapsedTimer>
#include <QFile>
#include <QTextStream>
#include <QDir>
#include <algorithm>

namespace {

// 0.1x 时，解复用先读到的 2 秒音频最多会展开成 20 秒 PCM。
constexpr size_t kAudioBufferBytes = TimeStretch::kSampleRate * TimeStretch::kChannels *
                                     sizeof(int16_t) * 20;

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), m_ring(kAudioBufferBytes)
{
    using PlayerStyle::Icon;
    setWindowTitle(tr("Qt 视频播放器"));
    setAcceptDrops(true);
    resize(1240, 790);

    auto *central = new QWidget(this);
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(14, 8, 8, 6);
    root->setSpacing(10);

    m_header = new QWidget(central);
    auto *header = new QHBoxLayout(m_header);
    header->setContentsMargins(0, 0, 0, 0);
    header->setSpacing(8);
    auto *mediaText = new QVBoxLayout;
    mediaText->setSpacing(3);
    m_mediaTitle = new QLabel(m_header);
    m_mediaTitle->setTextFormat(Qt::PlainText);
    m_mediaTitle->setProperty("heading", true);
    m_mediaTitle->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_mediaTitle->installEventFilter(this);
    m_mediaDetails = new QLabel(m_header);
    m_mediaDetails->setProperty("muted", true);
    m_mediaDetails->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    mediaText->addWidget(m_mediaTitle);
    mediaText->addWidget(m_mediaDetails);
    header->addLayout(mediaText, 1);

    auto *openButton = new QPushButton(tr("打开文件"), m_header);
    openButton->setIcon(PlayerStyle::icon(Icon::Open));
    openButton->setToolTip(tr("打开视频（Ctrl+O）"));
    openButton->setCursor(Qt::PointingHandCursor);
    header->addWidget(openButton);
    auto *recentButton = new QToolButton(m_header);
    recentButton->setText(tr("最近"));
    recentButton->setAccessibleName(tr("最近打开"));
    recentButton->setToolTip(tr("最近打开的视频"));
    recentButton->setPopupMode(QToolButton::InstantPopup);
    recentButton->setCursor(Qt::PointingHandCursor);
    m_recentButtonMenu = new QMenu(recentButton);
    recentButton->setMenu(m_recentButtonMenu);
    header->addWidget(recentButton);
    auto *panelToggle = new QToolButton(m_header);
    panelToggle->setCursor(Qt::PointingHandCursor);
    header->addWidget(panelToggle);
    root->addWidget(m_header);

    auto *viewer = new QFrame(central);
    viewer->setObjectName("viewer");
    m_viewerLayout = new QVBoxLayout(viewer);
    m_viewerLayout->setContentsMargins(1, 1, 1, 1);
    m_viewerLayout->setSpacing(0);
    m_video = new VideoWidget(viewer);
    m_viewerLayout->addWidget(m_video, 1);
    m_video->installEventFilter(this);
    m_hud = new OverlayHud(viewer);
    m_viewerLayout->addWidget(m_hud);
    root->addWidget(viewer, 1);

    auto *timelinePanel = new QFrame(central);
    timelinePanel->setObjectName("timelinePanel");
    m_timelinePanel = timelinePanel;
    auto *timelineLayout = new QVBoxLayout(timelinePanel);
    timelineLayout->setContentsMargins(12, 8, 12, 8);
    timelineLayout->setSpacing(4);
    auto *timelineTitle = new QHBoxLayout;
    auto *timelineHeading = new QLabel(tr("时间线"), timelinePanel);
    timelineHeading->setProperty("heading", true);
    timelineTitle->addWidget(timelineHeading);
    timelineTitle->addStretch();
    auto *timelineHelp = new QLabel(tr("拖动空白处定位 · 拖动片段边缘微调"), timelinePanel);
    timelineHelp->setProperty("muted", true);
    timelineTitle->addWidget(timelineHelp);
    timelineLayout->addLayout(timelineTitle);
    m_timeline = new TimelineWidget(timelinePanel);
    m_timeline->setAccessibleName(tr("剪辑时间线"));
    timelineLayout->addWidget(m_timeline);
    root->addWidget(timelinePanel);
    setCentralWidget(central);

    m_segDock = new QDockWidget(tr("片段"), this);
    m_segDock->setObjectName("segmentsDock");
    m_segDock->setAllowedAreas(Qt::RightDockWidgetArea);
    m_segDock->setFeatures(QDockWidget::NoDockWidgetFeatures);
    m_segDock->setTitleBarWidget(new QWidget(m_segDock));
    auto *dockContents = new QWidget(m_segDock);
    auto *dockLayout = new QVBoxLayout(dockContents);
    dockLayout->setContentsMargins(0, 8, 14, 6);
    auto *panel = new QWidget(dockContents);
    panel->setObjectName("segmentPanel");
    panel->setAttribute(Qt::WA_StyledBackground);
    auto *pv = new QVBoxLayout(panel);
    pv->setContentsMargins(13, 12, 13, 12);
    pv->setSpacing(9);
    dockLayout->addWidget(panel);

    auto *panelHeading = new QHBoxLayout;
    auto *panelTitle = new QLabel(tr("片段"), panel);
    panelTitle->setProperty("heading", true);
    m_segmentCount = new QLabel(panel);
    m_segmentCount->setProperty("muted", true);
    panelHeading->addWidget(panelTitle);
    panelHeading->addStretch();
    panelHeading->addWidget(m_segmentCount);
    pv->addLayout(panelHeading);

    auto *markRow = new QHBoxLayout;
    markRow->setSpacing(6);
    m_markInBtn = new QPushButton(tr("设入点  ["), panel);
    m_markInBtn->setToolTip(tr("将当前时间设为片段入点"));
    m_markOutBtn = new QPushButton(tr("设出点  ]"), panel);
    m_markOutBtn->setToolTip(tr("设出点并自动添加片段"));
    m_clearMarksBtn = new QPushButton(tr("清除"), panel);
    m_clearMarksBtn->setToolTip(tr("清除当前入点和出点标记"));
    markRow->addWidget(m_markInBtn, 1);
    markRow->addWidget(m_markOutBtn, 1);
    markRow->addWidget(m_clearMarksBtn);
    pv->addLayout(markRow);

    m_markLabel = new QLabel(panel);
    m_markLabel->setObjectName("markReadout");
    m_markLabel->setProperty("muted", true);
    m_markLabel->setWordWrap(true);
    pv->addWidget(m_markLabel);

    m_segmentPages = new QStackedWidget(panel);
    m_segmentPages->setMinimumHeight(110);
    m_emptySegments = new QLabel(m_segmentPages);
    m_emptySegments->setWordWrap(true);
    m_emptySegments->setAlignment(Qt::AlignCenter);
    m_emptySegments->setMargin(12);
    m_emptySegments->setProperty("muted", true);
    m_emptySegments->setObjectName("emptySegments");
    m_segmentPages->addWidget(m_emptySegments);

    m_segTable = new QTableWidget(0, 4, m_segmentPages);
    m_segTable->setAccessibleName(tr("片段列表"));
    m_segTable->setHorizontalHeaderLabels({tr("#"), tr("入点"), tr("出点"), tr("时长")});
    m_segTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_segTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_segTable->verticalHeader()->hide();
    m_segTable->verticalHeader()->setDefaultSectionSize(33);
    m_segTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_segTable->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_segTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_segTable->setAlternatingRowColors(true);
    m_segTable->setShowGrid(false);
    m_segTable->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_segTable->setToolTip(tr("双击或按 Enter 定位。按住 Ctrl 点击可多选。"));
    m_segmentPages->addWidget(m_segTable);
    pv->addWidget(m_segmentPages, 1);

    auto *segBtns = new QHBoxLayout;
    segBtns->setSpacing(6);
    m_locateBtn = new QPushButton(tr("定位"), panel);
    m_deleteBtn = new QPushButton(tr("删除"), panel);
    segBtns->addWidget(m_locateBtn, 1);
    segBtns->addWidget(m_deleteBtn, 1);
    pv->addLayout(segBtns);
    m_exportSelBtn = new QPushButton(tr("导出所选片段"), panel);
    m_exportAllBtn = new QPushButton(tr("导出全部片段"), panel);
    m_exportAllBtn->setIcon(PlayerStyle::icon(Icon::Download, true));
    m_exportAllBtn->setProperty("primary", true);
    pv->addWidget(m_exportAllBtn);
    pv->addWidget(m_exportSelBtn);

    for (auto *button : panel->findChildren<QPushButton *>())
        button->setCursor(Qt::PointingHandCursor);
    m_segDock->setMinimumWidth(320);
    m_segDock->setWidget(dockContents);
    addDockWidget(Qt::RightDockWidgetArea, m_segDock);
    resizeDocks({m_segDock}, {334}, Qt::Horizontal);

    QMenu *fileMenu = menuBar()->addMenu(tr("文件(&F)"));
    auto *openAction = fileMenu->addAction(tr("打开文件…"), QKeySequence::Open,
                                           this, &MainWindow::onOpen);
    addAction(openAction);
    m_recentMenu = fileMenu->addMenu(tr("最近打开"));
    connect(m_recentMenu, &QMenu::aboutToShow, this, &MainWindow::rebuildRecentMenu);
    connect(m_recentButtonMenu, &QMenu::aboutToShow, this, &MainWindow::rebuildRecentMenu);
    connect(openAction, &QAction::changed, openButton, [openAction, openButton, recentButton] {
        openButton->setEnabled(openAction->isEnabled());
        recentButton->setEnabled(openAction->isEnabled());
    });
    m_openActions = {openAction, m_recentMenu->menuAction()};
    connect(openButton, &QPushButton::clicked, this, &MainWindow::onOpen);
    fileMenu->addSeparator();
    m_exportAllActions.append(fileMenu->addAction(tr("导出全部片段…"), QKeySequence("Ctrl+E"),
                                                   this, [this] { onExport(false); }));
    fileMenu->addAction(tr("设置 FFmpeg 路径…"), this, &MainWindow::onSetFfmpegPath);
    fileMenu->addSeparator();
    fileMenu->addAction(tr("退出"), QKeySequence("Ctrl+Q"), this, &QWidget::close);

    QMenu *playMenu = menuBar()->addMenu(tr("播放(&P)"));
    m_playAction = playMenu->addAction(tr("播放"), this, &MainWindow::onPlayPause);
    m_mediaActions.append(m_playAction);
    m_mediaActions.append(playMenu->addAction(tr("停止"), this, &MainWindow::onStop));
    m_mediaActions.append(playMenu->addAction(tr("上一帧"), QKeySequence(Qt::Key_Comma),
                                              this, [this] { onFrameStep(-1); }));
    m_mediaActions.append(playMenu->addAction(tr("下一帧"), QKeySequence(Qt::Key_Period),
                                              this, [this] { onFrameStep(1); }));
    playMenu->addSeparator();
    m_loopAction = playMenu->addAction(tr("循环播放"));
    m_loopAction->setCheckable(true);
    connect(m_loopAction, &QAction::toggled, this, &MainWindow::setLoop);
    m_fullscreenAction = playMenu->addAction(tr("全屏"), QKeySequence(Qt::Key_F), this,
                                             &MainWindow::onToggleFullscreen);
    m_mediaActions.append(m_fullscreenAction);
    playMenu->addSeparator();
    m_mediaActions.append(playMenu->addAction(tr("快退 5 秒"), this, [this] { onSeekOffset(-5); }));
    m_mediaActions.append(playMenu->addAction(tr("快进 5 秒"), this, [this] { onSeekOffset(5); }));

    QMenu *segMenu = menuBar()->addMenu(tr("片段(&S)"));
    m_mediaActions.append(segMenu->addAction(tr("设入点"), QKeySequence(Qt::Key_BracketLeft),
                                             this, &MainWindow::onMarkIn));
    m_mediaActions.append(segMenu->addAction(tr("设出点并添加片段"), QKeySequence(Qt::Key_BracketRight),
                                             this, &MainWindow::onMarkOut));
    m_mediaActions.append(segMenu->addAction(tr("清除标记"), this, &MainWindow::onClearMarks));
    segMenu->addSeparator();
    m_exportSelectedActions.append(segMenu->addAction(tr("导出所选片段…"), this,
                                                        [this] { onExport(true); }));
    m_exportAllActions.append(segMenu->addAction(tr("导出全部片段…"), this,
                                                  [this] { onExport(false); }));

    QMenu *viewMenu = menuBar()->addMenu(tr("视图(&V)"));
    m_segmentsAction = viewMenu->addAction(PlayerStyle::icon(Icon::Sidebar), tr("片段面板"));
    m_segmentsAction->setCheckable(true);
    m_segmentsAction->setToolTip(tr("显示或隐藏片段面板（Ctrl+B）"));
    m_segmentsAction->setShortcut(QKeySequence("Ctrl+B"));
    panelToggle->setDefaultAction(m_segmentsAction);
    panelToggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    connect(m_segmentsAction, &QAction::toggled, this, &MainWindow::setSegmentsVisible);
    addActions(m_mediaActions);

    QMenu *helpMenu = menuBar()->addMenu(tr("帮助(&H)"));
    helpMenu->addAction(tr("键盘快捷键"), QKeySequence(Qt::Key_F1), this, &MainWindow::onShortcuts);
    helpMenu->addAction(tr("关于"), this, &MainWindow::onAbout);

    m_statusInfo = new QLabel(this);
    m_statusInfo->setProperty("muted", true);
    m_statusInfo->setContentsMargins(10, 0, 0, 0);
    statusBar()->addWidget(m_statusInfo, 1);
    m_progress = new QProgressBar(this);
    m_progress->setFixedWidth(170);
    m_progress->hide();
    statusBar()->addPermanentWidget(m_progress);

    connect(&m_decoder, &DecoderThread::playbackEnded, this, &MainWindow::onPlaybackEnded);
    connect(&m_decoder, &DecoderThread::mediaError, this, &MainWindow::onMediaError);
    connect(m_video, &VideoWidget::openRequested, this, &MainWindow::onOpen);
    connect(m_video, &VideoWidget::clicked, this, &MainWindow::onPlayPause);
    connect(m_video, &VideoWidget::doubleClicked, this, &MainWindow::onToggleFullscreen);
    connect(m_video, &VideoWidget::seekOffset, this, &MainWindow::onSeekOffset);

    connect(m_hud, &OverlayHud::playPauseClicked, this, &MainWindow::onPlayPause);
    connect(m_hud, &OverlayHud::stopClicked, this, &MainWindow::onStop);
    connect(m_hud, &OverlayHud::frameStepRequested, this, &MainWindow::onFrameStep);
    connect(m_hud, &OverlayHud::seekRequested, this, &MainWindow::onSeek);
    connect(m_hud, &OverlayHud::muteToggled, this, &MainWindow::onMuteToggled);
    connect(m_hud, &OverlayHud::volumeChanged, this, &MainWindow::onVolumeChanged);
    connect(m_hud, &OverlayHud::rateChanged, this, &MainWindow::onRateChanged);
    connect(m_hud, &OverlayHud::loopToggled, this, &MainWindow::setLoop);
    connect(m_hud, &OverlayHud::fullscreenClicked, this, &MainWindow::onToggleFullscreen);

    connect(m_markInBtn, &QPushButton::clicked, this, &MainWindow::onMarkIn);
    connect(m_markOutBtn, &QPushButton::clicked, this, &MainWindow::onMarkOut);
    connect(m_clearMarksBtn, &QPushButton::clicked, this, &MainWindow::onClearMarks);
    connect(m_locateBtn, &QPushButton::clicked, this, &MainWindow::onSegmentLocate);
    connect(m_deleteBtn, &QPushButton::clicked, this, &MainWindow::onSegmentDelete);
    connect(m_exportSelBtn, &QPushButton::clicked, this, [this] { onExport(true); });
    connect(m_exportAllBtn, &QPushButton::clicked, this, [this] { onExport(false); });
    connect(m_segTable, &QTableWidget::itemSelectionChanged, this, &MainWindow::updateSegmentActions);
    connect(m_segTable, &QTableWidget::currentCellChanged, this, &MainWindow::updateSegmentActions);
    connect(m_segTable, &QTableWidget::cellDoubleClicked, this, &MainWindow::onSegmentDoubleClicked);
    m_segTable->installEventFilter(this);

    connect(m_timeline, &TimelineWidget::scrubMoved, this, &MainWindow::onTimelineScrub);
    connect(m_timeline, &TimelineWidget::segmentGeometryChanged, this, &MainWindow::onTimelineSegmentChanged);
    connect(m_timeline, &TimelineWidget::segmentSelected, this, &MainWindow::onTimelineSegmentSelected);
    connect(m_timeline, &TimelineWidget::pendingGeometryChanged, this, &MainWindow::onTimelinePendingChanged);
    connect(m_timeline, &TimelineWidget::segmentDoubleClicked, this, &MainWindow::onTimelineSegmentDoubleClicked);

    connect(&m_exporter, &SegmentExporter::progress, this, &MainWindow::onExportProgress);
    connect(&m_exporter, &SegmentExporter::logLine, this, &MainWindow::onExportLog);
    connect(&m_exporter, &SegmentExporter::finished, this, &MainWindow::onExportFinished);

    m_tickTimer = new QTimer(this);
    m_tickTimer->setInterval(16);
    connect(m_tickTimer, &QTimer::timeout, this, &MainWindow::onTick);

    QSettings settings;
    m_volume = std::clamp(settings.value("audio/volume", 80).toInt(), 0, 100);
    m_muted = settings.value("audio/muted", false).toBool();
    m_rate = std::clamp(settings.value("playback/rate", 1.0).toDouble(), 0.1, 16.0);
    setLoop(settings.value("playback/loop", false).toBool());
    m_hud->setVolume(m_volume);
    m_hud->setMuted(m_muted);
    m_hud->setRate(m_rate);
    if (const auto geometry = settings.value("window/geometry").toByteArray(); !geometry.isEmpty())
        restoreGeometry(geometry);
    if (isFullScreen())
        setWindowState(windowState() & ~Qt::WindowFullScreen);
    if (const auto state = settings.value("window/state").toByteArray(); !state.isEmpty())
        restoreState(state);
    setSegmentsVisible(settings.value("window/showSegments", true).toBool());
    updateUiForMedia();
}


MainWindow::~MainWindow()
{
    m_tickTimer->stop();
    closeMedia();
}

// ================= 播放控制 =================

void MainWindow::doPlay()
{
    if (!m_decoder.isOpen())
        return;
    if (m_decoder.hasEnded() || (m_duration > 0 && m_decoder.position() >= m_duration)) {
        onSeek(0.0);
        m_lastFrame = QImage();
        m_video->clearImage();
    }
    m_sink.setPaused(false);
    m_decoder.setPaused(false);
    setPlayingUi(true);
}

void MainWindow::doPause()
{
    if (!m_decoder.isOpen())
        return;
    m_decoder.setPaused(true);
    m_sink.setPaused(true);
    setPlayingUi(false);
}

void MainWindow::doStop()
{
    if (!m_decoder.isOpen())
        return;
    doPause();
    onSeek(0.0);
}

void MainWindow::onPlayPause()
{
    if (!m_decoder.isOpen())
        return;
    if (m_decoder.pausedState())
        doPlay();
    else
        doPause();
}

void MainWindow::onStop()
{
    doStop();
}

void MainWindow::onSeek(double pts)
{
    if (!m_decoder.isOpen())
        return;
    pts = std::clamp(pts, 0.0, m_duration > 0 ? m_duration : std::max(0.0, pts));
    m_decoder.requestSeek(pts);
}

void MainWindow::onSeekOffset(double delta)
{
    onSeek(m_decoder.position() + delta);
}

void MainWindow::onFrameStep(int direction)
{
    if (!m_decoder.isOpen())
        return;
    if (!m_decoder.pausedState())
        doPause();
    const double base = m_lastFrame.isNull() ? m_decoder.position() : m_lastFramePts;
    onSeek(base + direction / m_fps);
}

void MainWindow::onRateChanged(double rate)
{
    rate = std::clamp(std::round(rate * 10.0) / 10.0, 0.1, 16.0);
    if (std::fabs(rate - m_rate) < 1e-9)
        return;

    m_rate = rate;
    m_decoder.setRate(rate);
    m_hud->setRate(rate);
    QSettings().setValue("playback/rate", rate);
}

void MainWindow::onVolumeChanged(int value)
{
    m_volume = std::clamp(value, 0, 100);
    m_hud->setVolume(m_volume);
    m_sink.setVolume(m_volume / 100.0);
    QSettings().setValue("audio/volume", m_volume);
}

void MainWindow::onMuteToggled(bool muted)
{
    m_muted = muted;
    m_sink.setMuted(muted);
    QSettings().setValue("audio/muted", muted);
    m_hud->setMuted(muted);
}

void MainWindow::setLoop(bool loop)
{
    m_loop = loop;
    const QSignalBlocker blocker(m_loopAction);
    m_loopAction->setChecked(loop);
    m_hud->setLoop(loop);
    QSettings().setValue("playback/loop", loop);
}

void MainWindow::onToggleFullscreen()
{
    if (!m_isFullscreen && !m_decoder.isOpen())
        return;
    m_isFullscreen = !m_isFullscreen;
    if (m_isFullscreen) {
        m_wasMaximized = isMaximized();
        m_viewerLayout->removeWidget(m_hud);
        m_hud->setParent(m_video);
        setPanelsVisible(false);
        showFullScreen();
        positionFullscreenHud();
    } else {
        if (m_wasMaximized)
            showMaximized();
        else
            showNormal();
        m_hud->setParent(m_video->parentWidget());
        m_viewerLayout->addWidget(m_hud);
        setPanelsVisible(true);
    }
    m_fullscreenAction->setText(m_isFullscreen ? tr("退出全屏") : tr("全屏"));
    m_hud->setFullscreen(m_isFullscreen);
    m_video->setFocus();
}

void MainWindow::setPanelsVisible(bool visible)
{
    m_header->setVisible(visible);
    m_timelinePanel->setVisible(visible);
    m_segDock->setVisible(visible && m_showSegments);
    menuBar()->setVisible(visible);
    statusBar()->setVisible(visible);
    centralWidget()->layout()->setContentsMargins(visible ? 14 : 0, visible ? 8 : 0,
                                                  visible ? (m_showSegments ? 8 : 14) : 0,
                                                  visible ? 6 : 0);
    m_viewerLayout->setContentsMargins(visible ? 1 : 0, visible ? 1 : 0,
                                       visible ? 1 : 0, visible ? 1 : 0);
}

void MainWindow::positionFullscreenHud()
{
    const int margin = 18;
    const int width = std::min(900, m_video->width() - 2 * margin);
    const int height = m_hud->sizeHint().height();
    m_hud->setGeometry((m_video->width() - width) / 2, m_video->height() - height - margin,
                       width, height);
}

void MainWindow::setSegmentsVisible(bool visible)
{
    if (m_segmentsAction->isChecked() != visible) {
        m_segmentsAction->setChecked(visible);
        return;
    }
    m_showSegments = visible;
    m_segDock->setVisible(visible && !m_isFullscreen);
    if (!m_isFullscreen)
        centralWidget()->layout()->setContentsMargins(14, 8, visible ? 8 : 14, 6);
}

void MainWindow::onPlaybackEnded()
{
    if (!m_decoder.hasEnded())
        return;
    if (m_loop) {
        onSeek(0.0);
        m_lastFrame = QImage();
        m_video->clearImage();
        doPlay();
        return;
    }
    doPause();
}

void MainWindow::onMediaError(const QString &msg)
{
    if (m_isFullscreen)
        onToggleFullscreen();
    closeMedia();
    QMessageBox::warning(this, tr("播放错误"), msg);
}

void MainWindow::onTick()
{
    if (!m_decoder.isOpen())
        return;

    const double t = m_decoder.position();

    // VP_DEBUG 开启时定期记录时钟、显示帧和解码器状态。
    static const bool debugPlayback = qEnvironmentVariableIsSet("VP_DEBUG");
    if (debugPlayback) {
        static QElapsedTimer dbgTimer;
        static qint64 dbgTick = 0;
        static bool dbgInit = false;
        if (!dbgInit) {
            dbgTimer.start();
            dbgInit = true;
        }
        if (++dbgTick % 6 == 0) {
            QFile f(QDir::tempPath() + "/vp_debug.log");
            if (f.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
                QTextStream ts(&f);
                ts << "wall=" << QString::number(dbgTimer.elapsed() / 1000.0, 'f', 2)
                   << " clock=" << QString::number(t, 'f', 2)
                   << " frame=" << QString::number(m_lastFramePts, 'f', 3)
                   << " queued=" << m_decoder.queuedFrames()
                   << " pushed=" << m_decoder.dbgFramesPushed()
                   << " pops=" << m_decoder.dbgPops()
                   << " erase=" << m_decoder.dbgErase()
                   << " discard=" << m_decoder.dbgDiscard()
                   << " waitSpins=" << m_decoder.dbgWaitSpins()
                   << " paceCalls=" << m_decoder.dbgPaceCalls()
                   << " paceSleepMs=" << m_decoder.dbgPaceSleep()
                   << " sinkOpen=" << (m_sink.isOpen() ? 1 : 0)
                   << " ringReadable=" << m_ring.readable()
                   << " dPaused=" << (m_decoder.pausedState() ? 1 : 0)
                   << '\n';
            }
        }
    }

    m_timeline->setPosition(t);
    m_hud->setPosition(t);

    QImage img;
    double pts;
    if (m_decoder.popFrameIfReady(t + 0.002, img, pts)) {
        m_lastFrame = img;
        m_lastFramePts = pts;
        m_video->setImage(img);
    }
}

// ================= 片段标记 =================

void MainWindow::onMarkIn()
{
    if (!m_decoder.isOpen())
        return;
    m_pendingIn = m_decoder.position();
    if (m_pendingOut >= 0 && m_pendingOut <= m_pendingIn)
        m_pendingOut = -1.0;
    refreshMarkLabel();
    syncTimelineFromModel();
}

void MainWindow::onMarkOut()
{
    if (!m_decoder.isOpen())
        return;
    if (m_pendingIn < 0) {
        statusBar()->showMessage(tr("请先设置入点（[）"), 4000);
        return;
    }
    const double out = m_decoder.position();
    if (out <= m_pendingIn) {
        statusBar()->showMessage(tr("出点必须晚于入点"), 4000);
        return;
    }
    // 设出点后直接添加片段
    Segment seg;
    seg.start = m_pendingIn;
    seg.end = (m_duration > 0) ? std::min(out, m_duration) : out;
    m_segments.append(seg);
    m_pendingIn = m_pendingOut = -1.0;
    refreshMarkLabel();
    rebuildSegmentTable();
    m_segTable->selectRow(m_segments.size() - 1);
    syncTimelineFromModel();
    statusBar()->showMessage(tr("已添加片段 %1").arg(m_segments.size()), 2500);
}

void MainWindow::onClearMarks()
{
    m_pendingIn = m_pendingOut = -1.0;
    refreshMarkLabel();
    syncTimelineFromModel();
}

void MainWindow::onSegmentLocate()
{
    const auto *selection = m_segTable->selectionModel();
    const auto rows = selection->selectedRows();
    if (rows.isEmpty())
        return;
    const QModelIndex current = selection->currentIndex();
    const int row = selection->isSelected(current) ? current.row() : rows.first().row();
    onSeek(m_segments.at(row).start);
}

void MainWindow::onSegmentDelete()
{
    QList<int> selected;
    for (const auto &index : m_segTable->selectionModel()->selectedRows())
        selected.append(index.row());
    std::sort(selected.begin(), selected.end(), std::greater<int>());
    for (int r : selected) {
        if (r >= 0 && r < m_segments.size())
            m_segments.removeAt(r);
    }
    rebuildSegmentTable();
    syncTimelineFromModel();
    if (!selected.isEmpty())
        statusBar()->showMessage(tr("已删除 %1 个片段").arg(selected.size()), 2500);
}

void MainWindow::onSegmentDoubleClicked(int row, int)
{
    if (row >= 0 && row < m_segments.size())
        onSeek(m_segments.at(row).start);
}

// ================= 时间线交互 =================

void MainWindow::onTimelineScrub(double seconds)
{
    onSeek(seconds);
}

void MainWindow::onTimelineSegmentChanged(int index, double start, double end)
{
    if (index < 0 || index >= m_segments.size())
        return;
    m_segments[index].start = start;
    m_segments[index].end = end;
    updateSegmentRow(index);
    m_hud->setSegments(m_segments);
}

void MainWindow::onTimelineSegmentSelected(int index)
{
    if (index >= 0 && index < m_segTable->rowCount())
        m_segTable->selectRow(index);
}

void MainWindow::onTimelinePendingChanged(double inPoint, double outPoint)
{
    m_pendingIn = inPoint;
    m_pendingOut = outPoint;
    refreshMarkLabel();
}

void MainWindow::onTimelineSegmentDoubleClicked(int index)
{
    if (index >= 0 && index < m_segments.size())
        onSeek(m_segments.at(index).start);
}

// ================= 片段列表 =================

void MainWindow::rebuildSegmentTable()
{
    m_segTable->setRowCount(m_segments.size());
    for (int i = 0; i < m_segments.size(); ++i)
        updateSegmentRow(i);

    m_segmentCount->setText(tr("%1 个片段").arg(m_segments.size()));
    m_segmentPages->setCurrentWidget(m_segments.isEmpty()
                                         ? static_cast<QWidget *>(m_emptySegments)
                                         : m_segTable);
    updateSegmentActions();
}

void MainWindow::updateSegmentActions()
{
    const auto rows = m_segTable->selectionModel()->selectedRows();
    const QModelIndex current = m_segTable->currentIndex();
    const bool exporting = m_exporter.isRunning();
    const int active = rows.isEmpty() ? -1
                       : m_segTable->selectionModel()->isSelected(current) ? current.row()
                       : rows.first().row();
    m_timeline->setSelectedIndex(active);
    m_locateBtn->setEnabled(!rows.isEmpty());
    m_deleteBtn->setEnabled(!rows.isEmpty());
    m_exportSelBtn->setEnabled(!exporting && !rows.isEmpty());
    m_exportAllBtn->setEnabled(!exporting && !m_segments.isEmpty());
    for (auto *action : m_exportSelectedActions)
        action->setEnabled(m_exportSelBtn->isEnabled());
    for (auto *action : m_exportAllActions)
        action->setEnabled(m_exportAllBtn->isEnabled());
    for (auto *action : m_openActions)
        action->setEnabled(!exporting);
}

void MainWindow::updateSegmentRow(int row)
{
    if (row < 0 || row >= m_segments.size() || row >= m_segTable->rowCount())
        return;
    const Segment &seg = m_segments.at(row);
    const QStringList values = {QString::number(row + 1), formatTime(seg.start),
                                formatTime(seg.end), formatTime(seg.duration())};
    for (int column = 0; column < values.size(); ++column) {
        auto *cell = m_segTable->item(row, column);
        if (!cell) {
            cell = new QTableWidgetItem;
            cell->setTextAlignment(Qt::AlignCenter);
            m_segTable->setItem(row, column, cell);
        }
        cell->setText(values.at(column));
        cell->setToolTip(values.at(column));
    }
}

void MainWindow::refreshMarkLabel()
{
    m_markOutBtn->setEnabled(m_decoder.isOpen() && m_pendingIn >= 0);
    m_clearMarksBtn->setEnabled(m_pendingIn >= 0 || m_pendingOut >= 0);
    const QString in = m_pendingIn >= 0 ? formatTime(m_pendingIn) : "—";
    const QString out = m_pendingOut >= 0 ? formatTime(m_pendingOut) : "—";
    QString dur;
    if (m_pendingIn >= 0 && m_pendingOut > m_pendingIn)
        dur = tr("（时长 %1）").arg(formatTime(m_pendingOut - m_pendingIn));
    m_markLabel->setText(tr("入点 %1  ·  出点 %2%3").arg(in, out, dur));
}

void MainWindow::syncTimelineFromModel()
{
    m_timeline->setSegments(m_segments);
    m_timeline->setPending(m_pendingIn, m_pendingOut);
    m_hud->setSegments(m_segments);
}

// ================= 导出 =================

QList<Segment> MainWindow::segmentsForExport(bool selectedOnly) const
{
    QList<Segment> result;
    if (!selectedOnly) {
        result = m_segments;
    } else {
        QList<int> rows;
        for (const auto &index : m_segTable->selectionModel()->selectedRows())
            rows.append(index.row());
        std::sort(rows.begin(), rows.end());
        for (int r : rows) {
            if (r >= 0 && r < m_segments.size())
                result.append(m_segments.at(r));
        }
    }
    QList<Segment> valid;
    for (const Segment &s : result) {
        if (s.valid() && (m_duration <= 0 || s.end <= m_duration + 0.01))
            valid.append(s);
    }
    return valid;
}

void MainWindow::onExport(bool selectedOnly)
{
    if (m_currentFile.isEmpty() || m_exporter.isRunning())
        return;
    const QList<Segment> segs = segmentsForExport(selectedOnly);
    if (segs.isEmpty()) {
        QMessageBox::information(this, tr("提示"), tr("没有可导出的片段。"));
        return;
    }
    if (FfmpegPath::current().isEmpty()) {
        QMessageBox::warning(this, tr("缺少 FFmpeg"),
                             tr("未找到 ffmpeg.exe。\n请先在“文件 → 设置 FFmpeg 路径…”中指定。"));
        onSetFfmpegPath();
        return;
    }
    startExportInternal(segs);
}

void MainWindow::startExportInternal(const QList<Segment> &segs)
{
    ExportDialog dlg(this);
    QSettings s;
    dlg.setDefaults(m_currentFile, s.value("export/lastDir").toString());
    if (!dlg.exec())
        return;
    SegmentExporter::Options opts = dlg.options();
    if (opts.outDir.isEmpty()) {
        QMessageBox::warning(this, tr("提示"), tr("请选择输出目录。"));
        return;
    }
    s.setValue("export/lastDir", opts.outDir);

    m_exporter.exportSegments(segs, opts);
    m_progress->setValue(0);
    m_progress->show();
    updateSegmentActions();
    statusBar()->showMessage(tr("正在导出…"));
}

void MainWindow::onExportProgress(int segIndex, int total, double frac)
{
    const int overall =
        static_cast<int>((segIndex - 1 + frac) * 100.0 / std::max(1, total));
    m_progress->setValue(std::clamp(overall, 0, 100));
}

void MainWindow::onExportLog(const QString &line)
{
    statusBar()->showMessage(line, 4000);
}

void MainWindow::onExportFinished(bool ok, const QString &message)
{
    m_progress->setVisible(false);
    updateSegmentActions();
    statusBar()->showMessage(ok ? tr("导出完成") : tr("导出失败"), 5000);
    if (ok)
        QMessageBox::information(this, tr("导出完成"), message);
    else
        QMessageBox::warning(this, tr("导出失败"), message);
}

void MainWindow::onSetFfmpegPath()
{
    const QString current = FfmpegPath::current();
    const QString file = QFileDialog::getOpenFileName(
        this, tr("选择 ffmpeg.exe"),
        current.isEmpty() ? QString() : QFileInfo(current).absolutePath(),
        tr("可执行文件 (ffmpeg.exe *.exe);;所有文件 (*)"));
    if (file.isEmpty())
        return;
    if (FfmpegPath::setCustom(file))
        QMessageBox::information(this, tr("设置成功"),
                                 tr("FFmpeg 路径已保存：\n%1").arg(file));
    else
        QMessageBox::warning(this, tr("设置失败"), tr("文件不存在或不可执行。"));
}

void MainWindow::onAbout()
{
    QMessageBox::about(
        this, tr("关于"),
        tr("<h3>Qt 视频播放器</h3>"
           "<p>基于 Qt 6 与 FFmpeg 的桌面视频播放器（剪辑风格界面）。</p>"
           "<ul>"
           "<li>主流视频格式（FFmpeg 解码）</li>"
           "<li>倍速 0.1x ~ 16.0x（步进 0.1，变速不变调）</li>"
           "<li>宽幅时间线：拖拽移动/拖边调整片段，入出点手柄</li>"
           "<li>设出点后自动添加片段，支持多片段</li>"
           "<li>无损导出：流复制（-c copy），不重新编码</li>"
           "<li>全屏播放：F / 双击画面，Esc 退出</li>"
           "</ul>"
           "<p>FFmpeg：%1</p>")
        .arg(FfmpegPath::current().isEmpty() ? tr("未找到") : FfmpegPath::current()));
}

void MainWindow::onShortcuts()
{
    QMessageBox::information(this, tr("键盘快捷键"),
        tr("Ctrl+O　打开视频\n"
           "空格　播放 / 暂停\n"
           "← / →　后退 / 前进 5 秒\n"
           "↑ / ↓　调节音量\n"
           "M　静音 / 取消静音\n"
           ", / .　上一帧 / 下一帧\n"
           "Home / End　跳到开头 / 结尾\n"
           "F / Esc　切换全屏 / 退出全屏\n"
           "[ / ]　设入点 / 设出点并添加片段\n"
           "Enter / Delete　在片段列表中定位 / 删除\n"
           "Ctrl+B　显示 / 隐藏片段面板\n"
           "Ctrl+E　导出全部片段"));
}

// ================= 文件加载 =================

void MainWindow::openFile(const QString &path)
{
    loadMedia(path);
}

void MainWindow::onOpen()
{
    if (m_exporter.isRunning())
        return;
    QSettings s;
    const QString dir = s.value("file/lastDir").toString();
    const QString file = QFileDialog::getOpenFileName(
        this, tr("打开视频文件"), dir,
        tr("视频文件 (*.mp4 *.mkv *.avi *.mov *.wmv *.flv *.webm *.ts *.m2ts *.mpg "
           "*.mpeg *.3gp *.rm *.rmvb *.vob *.m4v *.ogv *.asf);;所有文件 (*)"));
    if (file.isEmpty())
        return;
    loadMedia(file);
}

void MainWindow::rebuildRecentMenu()
{
    const auto paths = QSettings().value("file/recent").toStringList();
    for (auto *menu : {m_recentMenu, m_recentButtonMenu}) {
        menu->clear();
        for (const QString &path : paths) {
            const QFileInfo info(path);
            if (!info.isFile())
                continue;
            const QString name = info.fileName();
            const QString label = menu->fontMetrics().elidedText(name, Qt::ElideMiddle, 260);
            auto *action = menu->addAction(QString(label).replace("&", "&&"),
                                           this, [this, path] { loadMedia(path); });
            action->setToolTip(QDir::toNativeSeparators(path));
        }
        if (menu->isEmpty())
            menu->addAction(tr("暂无最近文件"))->setEnabled(false);
        menu->setToolTipsVisible(true);
    }
}

void MainWindow::rememberFile(const QString &path)
{
    QSettings settings;
    auto paths = settings.value("file/recent").toStringList();
    paths.removeIf([&path](const QString &entry) {
        return entry.compare(path, Qt::CaseInsensitive) == 0 || !QFileInfo(entry).isFile();
    });
    paths.prepend(path);
    while (paths.size() > 8)
        paths.removeLast();
    settings.setValue("file/recent", paths);
    settings.setValue("file/lastDir", QFileInfo(path).absolutePath());
}

void MainWindow::loadMedia(const QString &path)
{
    if (m_exporter.isRunning())
        return;
    const QFileInfo file(path);
    if (!file.isFile()) {
        statusBar()->showMessage(tr("找不到文件 %1").arg(file.fileName()), 6000);
        return;
    }
    closeMedia();

    QString err;
    m_decoder.setAudioRing(&m_ring);
    m_decoder.setAudioEnabled(true);
    m_decoder.setRate(m_rate);
    if (!m_decoder.open(file.absoluteFilePath(), &err)) {
        QMessageBox::warning(this, tr("无法打开"), err);
        statusBar()->showMessage(tr("打开失败：%1").arg(err), 6000);
        return;
    }

    m_currentFile = file.absoluteFilePath();
    rememberFile(m_currentFile);
    m_duration = m_decoder.duration();
    m_fps = m_decoder.fps() > 0 ? m_decoder.fps() : 25.0;

    m_sink.setPaused(true);
    if (m_decoder.hasAudio()) {
        if (!m_sink.open(&m_ring)) {
            m_decoder.setAudioEnabled(false);
            statusBar()->showMessage(tr("音频输出不可用，仅播放视频画面"), 5000);
        } else {
            m_sink.setVolume(m_volume / 100.0);
            m_sink.setMuted(m_muted);
        }
    }

    updateUiForMedia();
    m_decoder.start();
    doPlay();
    m_tickTimer->start();
    if (!m_isFullscreen)
        m_video->setFocus();
}

void MainWindow::closeMedia()
{
    m_tickTimer->stop();
    m_decoder.setAudioEnabled(false);
    m_sink.close();
    m_decoder.closeMedia();
    m_ring.clear();
    m_video->clearImage();
    m_lastFrame = QImage();
    m_lastFramePts = 0.0;
    m_currentFile.clear();
    m_duration = 0.0;
    m_segments.clear();
    m_pendingIn = m_pendingOut = -1.0;
    syncTimelineFromModel();
    updateUiForMedia();
}

void MainWindow::updateUiForMedia()
{
    const bool hasMedia = m_decoder.isOpen();
    for (auto *action : m_mediaActions)
        action->setEnabled(hasMedia);
    m_markInBtn->setEnabled(hasMedia);
    m_video->setMediaAvailable(hasMedia);
    m_hud->setMediaAvailable(hasMedia);
    m_timeline->setDuration(m_duration);
    m_timeline->setPosition(0.0);
    m_hud->setDuration(m_duration);
    m_hud->setPosition(0.0);

    const QFileInfo info(m_currentFile);
    const QString title = hasMedia ? info.fileName() : tr("Qt 视频播放器");
    m_mediaTitle->setAccessibleName(title);
    m_mediaTitle->setText(m_mediaTitle->fontMetrics().elidedText(title, Qt::ElideMiddle,
                                                                m_mediaTitle->width()));
    m_mediaTitle->setToolTip(hasMedia ? QDir::toNativeSeparators(m_currentFile) : QString());
    setWindowTitle(hasMedia ? tr("%1 · Qt 视频播放器").arg(title) : title);

    const QSize size = m_decoder.videoSize();
    m_mediaDetails->setText(hasMedia ? tr("%1 × %2  ·  %3 fps  ·  %4")
                                          .arg(size.width()).arg(size.height()).arg(m_fps, 0, 'f', 2)
                                          .arg(info.suffix().toUpper())
                                    : tr("本地播放与片段剪辑"));
    m_mediaDetails->setToolTip(hasMedia ? tr("视频 %1\n音频 %2")
                                             .arg(m_decoder.videoCodecInfo(),
                                                  m_decoder.hasAudio() ? m_decoder.audioCodecInfo()
                                                                       : tr("无音轨"))
                                        : QString());
    m_emptySegments->setText(hasMedia ? tr("用 [ 标记入点，用 ] 设出点并添加片段。")
                                     : tr("打开视频后即可标记片段。"));
    refreshMarkLabel();
    rebuildSegmentTable();
    setPlayingUi(false);
}

void MainWindow::setPlayingUi(bool playing)
{
    m_playAction->setText(playing ? tr("暂停") : tr("播放"));
    m_hud->setPlaying(playing);
    m_statusInfo->setText(!m_decoder.isOpen() ? tr("未打开视频")
                         : playing ? tr("正在播放") : tr("已暂停"));
}

// ================= 事件 =================

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_exporter.isRunning()) {
        const auto ret = QMessageBox::question(
            this, tr("正在导出"),
            tr("片段导出尚未完成，确定要退出吗？（将取消导出）"));
        if (ret != QMessageBox::Yes) {
            event->ignore();
            return;
        }
    }
    if (m_isFullscreen)
        onToggleFullscreen();
    QSettings s;
    s.setValue("window/geometry", saveGeometry());
    s.setValue("window/state", saveState());
    s.setValue("window/showSegments", m_showSegments);
    closeMedia();
    event->accept();
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    if (!m_exporter.isRunning() && event->mimeData()->urls().size() == 1 &&
        QFileInfo(event->mimeData()->urls().first().toLocalFile()).isFile()) {
        m_video->setDropActive(true);
        event->acceptProposedAction();
    }
}

void MainWindow::dragLeaveEvent(QDragLeaveEvent *event)
{
    m_video->setDropActive(false);
    event->accept();
}

void MainWindow::dropEvent(QDropEvent *event)
{
    m_video->setDropActive(false);
    const QList<QUrl> urls = event->mimeData()->urls();
    if (urls.size() != 1 || m_exporter.isRunning())
        return;
    const QString path = urls.first().toLocalFile();
    if (!QFileInfo(path).isFile())
        return;
    event->acceptProposedAction();
    loadMedia(path);
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_video && m_hud && m_isFullscreen) {
        if (event->type() == QEvent::Resize)
            positionFullscreenHud();
        else if (event->type() == QEvent::MouseMove)
            m_hud->activity();
    } else if (watched == m_mediaTitle && event->type() == QEvent::Resize) {
        m_mediaTitle->setText(m_mediaTitle->fontMetrics().elidedText(m_mediaTitle->accessibleName(),
                                                                    Qt::ElideMiddle, m_mediaTitle->width()));
    } else if (watched == m_segTable && event->type() == QEvent::KeyPress) {
        const auto *key = static_cast<QKeyEvent *>(event);
        if (key->key() == Qt::Key_Delete) {
            onSegmentDelete();
            return true;
        }
        if (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) {
            onSegmentLocate();
            return true;
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::keyPressEvent(QKeyEvent *event)
{
    if (event->modifiers() != Qt::NoModifier) {
        QMainWindow::keyPressEvent(event);
        return;
    }
    switch (event->key()) {
    case Qt::Key_Escape:
        if (m_isFullscreen)
            onToggleFullscreen();
        else
            QMainWindow::keyPressEvent(event);
        break;
    case Qt::Key_Space:
        if (!event->isAutoRepeat())
            onPlayPause();
        break;
    case Qt::Key_Left:
        onSeekOffset(-5);
        break;
    case Qt::Key_Right:
        onSeekOffset(5);
        break;
    case Qt::Key_M:
        if (!event->isAutoRepeat())
            onMuteToggled(!m_muted);
        break;
    case Qt::Key_Up:
        onVolumeChanged(m_volume + 5);
        break;
    case Qt::Key_Down:
        onVolumeChanged(m_volume - 5);
        break;
    case Qt::Key_Home:
        onSeek(0.0);
        break;
    case Qt::Key_End:
        if (m_duration > 0)
            onSeek(m_duration - 0.1);
        break;
    default:
        QMainWindow::keyPressEvent(event);
    }
}
