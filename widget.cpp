#include "widget.h"

#include <QAudioOutput>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QMediaPlayer>
#include <QMimeData>
#include <QMouseEvent>
#include <QPushButton>
#include <QSlider>
#include <QUrl>
#include <QVBoxLayout>
#include <QVideoWidget>

// 打开文件夹时认可的媒体后缀
static const QStringList kMediaSuffixes = {
    QStringLiteral("mp4"), QStringLiteral("mkv"), QStringLiteral("avi"),
    QStringLiteral("mov"), QStringLiteral("wmv"), QStringLiteral("flv"),
    QStringLiteral("webm"), QStringLiteral("m4v"), QStringLiteral("ts"),
    QStringLiteral("mp3"), QStringLiteral("wav"), QStringLiteral("flac"),
    QStringLiteral("m4a"), QStringLiteral("ogg")
};

Widget::Widget(QWidget *parent)
    : QWidget(parent)
    , player(new QMediaPlayer(this))
    , audio(new QAudioOutput(this))
{
    setupUi();

    // 控制栏按钮
    connect(openButton, &QPushButton::clicked, this, &Widget::openFile);
    connect(folderButton, &QPushButton::clicked, this, &Widget::openFolder);
    connect(prevButton, &QPushButton::clicked, this, &Widget::playPrevious);
    connect(nextButton, &QPushButton::clicked, this, &Widget::playNext);
    connect(playButton, &QPushButton::clicked, this, &Widget::togglePlay);
    connect(stopButton, &QPushButton::clicked, this, &Widget::stopPlayback);
    connect(fullScreenButton, &QPushButton::clicked, this, &Widget::toggleFullScreen);

    // 点击列表项直接播放
    connect(playlist, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        playFile(item->data(Qt::UserRole).toString());
    });

    // 进度条：仅在用户操作时跳转，屏蔽程序回填位置引起的信号
    connect(seekSlider, &QSlider::valueChanged, this, [this](int value) {
        if (!seekSlider->signalsBlocked())
            seekTo(value);
    });
    connect(volumeSlider, &QSlider::valueChanged, this, &Widget::setVolume);

    // 播放器状态回传
    connect(player, &QMediaPlayer::positionChanged, this, &Widget::updatePosition);
    connect(player, &QMediaPlayer::durationChanged, this, &Widget::updateDuration);
    connect(player, &QMediaPlayer::playbackStateChanged, this, &Widget::updatePlayButton);

    // 播放结束自动切下一个；文件损坏则复位
    connect(player, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status) {
        if (status == QMediaPlayer::EndOfMedia)
            playNext();
        else if (status == QMediaPlayer::InvalidMedia)
            stopPlayback();
    });
}

Widget::~Widget() = default;

void Widget::setupUi()
{
    setWindowTitle(tr("视频播放器"));
    setAcceptDrops(true);
    resize(1120, 600);
    setMinimumSize(560, 320);

    // 视频画面区域
    video = new QVideoWidget(this);
    video->setStyleSheet("background: #000000;");
    video->setMinimumHeight(200);

    player->setVideoOutput(video);
    player->setAudioOutput(audio);
    audio->setVolume(0.8f);

    // 底部控制栏按钮（图标用 Unicode 字符，不依赖资源文件）
    openButton = new QPushButton(tr("打开"), this);
    folderButton = new QPushButton(tr("文件夹"), this);
    prevButton = new QPushButton(tr("⏮"), this);
    playButton = new QPushButton(tr("▶"), this);
    stopButton = new QPushButton(tr("■"), this);
    nextButton = new QPushButton(tr("⏭"), this);
    fullScreenButton = new QPushButton(tr("⛶"), this);

    for (auto *button : {prevButton, playButton, stopButton, nextButton, fullScreenButton}) {
        button->setObjectName("iconButton");
        button->setFixedSize(34, 34);
    }
    openButton->setToolTip(tr("打开单个文件"));
    folderButton->setToolTip(tr("打开文件夹，生成播放列表"));
    prevButton->setToolTip(tr("上一个"));
    playButton->setToolTip(tr("播放 / 暂停 (空格)"));
    stopButton->setToolTip(tr("停止"));
    nextButton->setToolTip(tr("下一个"));
    fullScreenButton->setToolTip(tr("全屏 (F)"));

    // 进度条：范围由媒体时长决定；音量条 0-100
    seekSlider = new QSlider(Qt::Horizontal, this);
    seekSlider->setRange(0, 0);

    volumeSlider = new QSlider(Qt::Horizontal, this);
    volumeSlider->setRange(0, 100);
    volumeSlider->setValue(80);
    volumeSlider->setFixedWidth(90);

    timeLabel = new QLabel(tr("00:00 / 00:00"), this);
    timeLabel->setMinimumWidth(96);
    timeLabel->setAlignment(Qt::AlignCenter);

    // 底部控制栏：打开 / 文件夹 / 上一个 / 播放 / 停止 / 下一个 / 进度 / 时间 / 音量 / 全屏
    controlBar = new QWidget(this);
    controlBar->setObjectName("controlBar");
    controlBar->setFixedHeight(52);

    auto *barLayout = new QHBoxLayout(controlBar);
    barLayout->setContentsMargins(12, 0, 12, 0);
    barLayout->setSpacing(8);
    barLayout->addWidget(openButton);
    barLayout->addWidget(folderButton);
    barLayout->addWidget(prevButton);
    barLayout->addWidget(playButton);
    barLayout->addWidget(stopButton);
    barLayout->addWidget(nextButton);
    barLayout->addWidget(seekSlider, 1);
    barLayout->addWidget(timeLabel);
    barLayout->addWidget(volumeSlider);
    barLayout->addWidget(fullScreenButton);

    // 右侧播放列表：默认隐藏，打开文件夹后显示
    playlist = new QListWidget(this);
    playlist->setObjectName("playlist");
    playlist->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto *playlistTitle = new QLabel(tr("播放列表"), this);
    playlistTitle->setObjectName("playlistTitle");

    playlistPanel = new QWidget(this);
    playlistPanel->setObjectName("playlistPanel");
    playlistPanel->setFixedWidth(230);
    playlistPanel->setVisible(false);

    auto *panelLayout = new QVBoxLayout(playlistPanel);
    panelLayout->setContentsMargins(0, 0, 0, 0);
    panelLayout->setSpacing(0);
    panelLayout->addWidget(playlistTitle);
    panelLayout->addWidget(playlist, 1);

    // 左侧纵向排列画面与控制栏，右侧为播放列表
    auto *playerColumn = new QWidget(this);
    auto *columnLayout = new QVBoxLayout(playerColumn);
    columnLayout->setContentsMargins(0, 0, 0, 0);
    columnLayout->setSpacing(0);
    columnLayout->addWidget(video, 1);
    columnLayout->addWidget(controlBar);

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(playerColumn, 1);
    layout->addWidget(playlistPanel);

    // 深色简约主题：控件扁平化，进度条与音量条统一细线风格
    setStyleSheet(R"(
        Widget { background: #0f0f11; }
        QWidget { color: #e8e8ea; font-family: "Microsoft YaHei UI", sans-serif; font-size: 13px; }
        #controlBar { background: #17171a; }
        QPushButton { background: transparent; border: none; border-radius: 6px; padding: 4px 10px; }
        QPushButton:hover { background: #26262b; }
        QPushButton:pressed { background: #33333a; }
        QPushButton#iconButton { font-size: 15px; padding: 0; color: #cfcfd4; }
        QSlider::groove:horizontal { height: 4px; background: #2c2c33; border-radius: 2px; }
        QSlider::sub-page:horizontal { background: #4f8cff; border-radius: 2px; }
        QSlider::handle:horizontal {
            width: 12px; height: 12px; margin: -4px 0; border-radius: 6px; background: #ffffff;
        }
        QSlider::handle:horizontal:hover { background: #4f8cff; }
        #playlistPanel { background: #141417; border-left: 1px solid #222228; }
        #playlistTitle { padding: 12px 12px 8px 12px; color: #9a9aa2; font-size: 12px; }
        QListWidget#playlist { background: transparent; border: none; outline: none; }
        QListWidget#playlist::item { padding: 8px 12px; color: #c6c6cc; }
        QListWidget#playlist::item:hover { background: #1e1e23; }
        QListWidget#playlist::item:selected { background: #2b3448; color: #ffffff; }
    )");
}

void Widget::openFile()
{
    // 常见音视频后缀过滤，也可选“所有文件”
    const QString path = QFileDialog::getOpenFileName(
        this, tr("打开视频"),
        QString(),
        tr("媒体文件 (*.mp4 *.mkv *.avi *.mov *.wmv *.flv *.webm *.m4v *.ts *.mp3 *.wav *.flac);;所有文件 (*)"));
    if (!path.isEmpty())
        playFile(path);
}

void Widget::openFolder()
{
    const QString dir = QFileDialog::getExistingDirectory(this, tr("打开文件夹"));
    if (!dir.isEmpty())
        loadFolder(dir);
}

void Widget::loadFolder(const QString &dir)
{
    // 按文件名顺序收集文件夹内的媒体文件（不含子目录）
    const QDir folder(dir);
    files.clear();
    const QStringList names = folder.entryList(QDir::Files, QDir::Name);
    for (const QString &name : names) {
        if (kMediaSuffixes.contains(QFileInfo(name).suffix().toLower()))
            files.append(folder.absoluteFilePath(name));
    }

    playlist->clear();
    for (const QString &path : files) {
        auto *item = new QListWidgetItem(QFileInfo(path).fileName(), playlist);
        item->setData(Qt::UserRole, path);
        item->setToolTip(path);
    }
    playlistPanel->setVisible(!files.isEmpty());

    if (files.isEmpty())
        stopPlayback();
    else
        playFile(files.first());
}

void Widget::playFile(const QString &path)
{
    if (!QFileInfo::exists(path))
        return;

    // 同步列表高亮；-1 表示该文件不在当前播放列表内
    currentIndex = files.indexOf(path);
    playlist->setCurrentRow(currentIndex);

    player->setSource(QUrl::fromLocalFile(path));
    player->play();
    // 标题栏显示当前文件名
    setWindowTitle(QFileInfo(path).fileName() + tr(" - 视频播放器"));
}

void Widget::playNext()
{
    if (currentIndex >= 0 && currentIndex + 1 < files.size())
        playFile(files.at(currentIndex + 1));
    else
        stopPlayback();
}

void Widget::playPrevious()
{
    if (currentIndex > 0)
        playFile(files.at(currentIndex - 1));
}

void Widget::togglePlay()
{
    if (player->source().isEmpty()) {
        // 还没有媒体时，先让用户选文件
        openFile();
        return;
    }
    if (player->playbackState() == QMediaPlayer::PlayingState)
        player->pause();
    else
        player->play();
}

void Widget::stopPlayback()
{
    player->stop();
    // 停止后手动复位进度条（期间屏蔽信号，避免触发 seek）
    seekSlider->blockSignals(true);
    seekSlider->setValue(0);
    seekSlider->blockSignals(false);
    timeLabel->setText(QStringLiteral("00:00 / ") + formatTime(player->duration()));
    updatePlayButton();
}

void Widget::seekTo(int position)
{
    player->setPosition(position);
    timeLabel->setText(formatTime(position) + QStringLiteral(" / ") + formatTime(player->duration()));
}

void Widget::setVolume(int value)
{
    audio->setVolume(value / 100.0);
}

void Widget::toggleFullScreen()
{
    if (isFullScreen())
        showNormal();
    else
        showFullScreen();
}

void Widget::updatePosition(qint64 position)
{
    // 用户正在拖动进度条时不回填，避免与手动跳转互相抢占
    if (!seekSlider->isSliderDown()) {
        seekSlider->blockSignals(true);
        seekSlider->setValue(int(position));
        seekSlider->blockSignals(false);
    }
    timeLabel->setText(formatTime(position) + QStringLiteral(" / ") + formatTime(player->duration()));
}

void Widget::updateDuration(qint64 duration)
{
    seekSlider->setRange(0, int(duration));
    timeLabel->setText(formatTime(player->position()) + QStringLiteral(" / ") + formatTime(duration));
}

void Widget::updatePlayButton()
{
    playButton->setText(player->playbackState() == QMediaPlayer::PlayingState
                            ? QStringLiteral("⏸")
                            : QStringLiteral("▶"));
}

QString Widget::formatTime(qint64 ms)
{
    // 超过 1 小时显示 hh:mm:ss，否则显示 mm:ss
    if (ms <= 0)
        return QStringLiteral("00:00");

    const qint64 total = ms / 1000;
    const qint64 hours = total / 3600;
    const qint64 minutes = (total % 3600) / 60;
    const qint64 seconds = total % 60;

    if (hours > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(hours)
            .arg(minutes, 2, 10, QLatin1Char('0'))
            .arg(seconds, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2")
        .arg(minutes, 2, 10, QLatin1Char('0'))
        .arg(seconds, 2, 10, QLatin1Char('0'));
}

void Widget::dragEnterEvent(QDragEnterEvent *event)
{
    // 拖入文件或文件夹时才接受拖放
    if (event->mimeData()->hasUrls())
        event->acceptProposedAction();
}

void Widget::dropEvent(QDropEvent *event)
{
    // 拖入文件夹则载入播放列表，拖入文件则直接播放
    const QList<QUrl> urls = event->mimeData()->urls();
    if (urls.isEmpty())
        return;

    const QString path = urls.first().toLocalFile();
    if (path.isEmpty())
        return;

    if (QFileInfo(path).isDir())
        loadFolder(path);
    else
        playFile(path);
    event->acceptProposedAction();
}

void Widget::keyPressEvent(QKeyEvent *event)
{
    // 空格播放/暂停，←/→ 前后 5 秒，↑/↓ 调音量，F 全屏，Esc 退出全屏
    switch (event->key()) {
    case Qt::Key_Space:
        togglePlay();
        break;
    case Qt::Key_Left:
        player->setPosition(qMax<qint64>(0, player->position() - 5000));
        break;
    case Qt::Key_Right:
        player->setPosition(qMin<qint64>(player->duration(), player->position() + 5000));
        break;
    case Qt::Key_Up:
        volumeSlider->setValue(volumeSlider->value() + 5);
        break;
    case Qt::Key_Down:
        volumeSlider->setValue(volumeSlider->value() - 5);
        break;
    case Qt::Key_F:
        toggleFullScreen();
        break;
    case Qt::Key_Escape:
        if (isFullScreen())
            showNormal();
        break;
    default:
        QWidget::keyPressEvent(event);
    }
}

void Widget::mouseDoubleClickEvent(QMouseEvent *event)
{
    // 双击画面切换全屏
    if (event->button() == Qt::LeftButton)
        toggleFullScreen();
}
