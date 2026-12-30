#ifndef WIDGET_H
#define WIDGET_H

#include <QStringList>
#include <QWidget>

class QAudioOutput;
class QLabel;
class QListWidget;
class QMediaPlayer;
class QPushButton;
class QSlider;
class QVideoWidget;

// 简约视频播放器主窗口：左侧播放画面与控制栏，右侧为文件夹播放列表
class Widget : public QWidget
{
    Q_OBJECT

public:
    explicit Widget(QWidget *parent = nullptr);
    ~Widget() override;

protected:
    // 拖拽、快捷键与双击画面手势
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;

private:
    void setupUi();                        // 创建界面与样式
    void openFile();                       // 弹出单文件选择框
    void openFolder();                     // 弹出文件夹选择框
    void loadFolder(const QString &dir);   // 扫描文件夹并载入播放列表
    void playFile(const QString &path);    // 播放指定文件
    void playNext();                       // 播放下一个（无下一个则停止）
    void playPrevious();                   // 播放上一个
    void togglePlay();                     // 播放/暂停切换
    void stopPlayback();                   // 停止并复位进度
    void seekTo(int position);             // 跳转到指定毫秒位置
    void setVolume(int value);             // 设置音量（0-100）
    void toggleFullScreen();               // 全屏/窗口切换
    void updatePosition(qint64 position);  // 同步进度条与时间
    void updateDuration(qint64 duration);  // 更新总时长
    void updatePlayButton();               // 刷新播放/暂停图标
    static QString formatTime(qint64 ms);  // 毫秒转 mm:ss / hh:mm:ss

    // 播放核心
    QMediaPlayer *player = nullptr;
    QAudioOutput *audio = nullptr;
    QVideoWidget *video = nullptr;

    // 底部控制栏
    QWidget *controlBar = nullptr;
    QPushButton *openButton = nullptr;
    QPushButton *folderButton = nullptr;
    QPushButton *prevButton = nullptr;
    QPushButton *playButton = nullptr;
    QPushButton *stopButton = nullptr;
    QPushButton *nextButton = nullptr;
    QPushButton *fullScreenButton = nullptr;
    QSlider *seekSlider = nullptr;
    QSlider *volumeSlider = nullptr;
    QLabel *timeLabel = nullptr;

    // 右侧播放列表
    QWidget *playlistPanel = nullptr;
    QListWidget *playlist = nullptr;
    QStringList files;          // 列表内文件的绝对路径
    int currentIndex = -1;      // 当前播放项，-1 表示不在列表内
};

#endif // WIDGET_H
