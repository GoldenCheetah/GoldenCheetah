/*
 * Copyright (c) 2026 GoldenCheetah
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the Free
 * Software Foundation; either version 2 of the License, or (at your option)
 * any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program; if not, write to the Free Software Foundation, Inc., 51
 * Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 */

#ifndef _GC_VideoHtmlWindow_h
#define _GC_VideoHtmlWindow_h

#include "GoldenCheetah.h"
#include "Context.h"
#include "RealtimeData.h"
#include "VideoSyncFile.h"
#include "ErgFile.h"

#include <QWidget>
#include <QSplitter>
#include <QPlainTextEdit>
#include <QCheckBox>
#include <QPushButton>
#include <QWebEngineView>
#include <QWebChannel>
#include <QVideoSink>
#include <QMediaPlayer>
#include <QAudioOutput>
#include <QImage>
#include <QRecursiveMutex>

class QTimer;
class QTableWidget;

class VideoHtmlWindow;

// This is the object that is exposed to the JavaScript environment of the chart, instead
// of the full HtmlChart object
class VideoHtmlChartBridge : public QObject
{
    Q_OBJECT
public:
    explicit VideoHtmlChartBridge(VideoHtmlWindow *chart, QObject *parent = nullptr);
    Q_INVOKABLE QString getChartConfig() const;

private:
    VideoHtmlWindow *m_chart;
};

class VideoHtmlWindow : public GcChartWindow
{
    Q_OBJECT

    Q_PROPERTY(QString html READ getHtml WRITE setHtml USER true)
    Q_PROPERTY(bool showEditor READ isEditorVisible WRITE setEditorVisible USER true)
    Q_PROPERTY(QString chartConfig READ getChartConfigString WRITE setChartConfigString USER true)
    Q_PROPERTY(bool showTitle READ isTitleVisible WRITE setTitleVisible USER true)
    Q_PROPERTY(bool keepAspectRatio READ isKeepAspectRatio WRITE setKeepAspectRatio USER true)

public:
    explicit VideoHtmlWindow(Context *context);
    ~VideoHtmlWindow();

    QString getHtml() const;
    void setHtml(const QString &text);

    QString getChartConfig() const;
    QString getChartConfigString() const;
    void setChartConfigString(const QString &config);

    bool isEditorVisible() const;
    void setEditorVisible(bool);

    bool isTitleVisible() const;
    void setTitleVisible(bool);

    bool isKeepAspectRatio() const;
    void setKeepAspectRatio(bool);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

public slots:
    void applyHtml();
    void telemetryUpdate(const RealtimeData &rtd);
    void startPlayback();
    void stopPlayback();
    void pausePlayback();
    void resumePlayback();
    void seekPlayback(long ms);
    void mediaSelected(QString filename);
    void showConfigChanged(Qt::CheckState state);
    void addConfigRow();
    void removeConfigRow();
    void configTableChanged();

protected:
    void resizeEvent(QResizeEvent *e) override;
    void showEvent(QShowEvent *e) override;

private slots:
    void showEditorChanged(Qt::CheckState state);
    void showTitleChanged(Qt::CheckState state);
    void keepAspectRatioChanged(Qt::CheckState state);

private:
    class VideoSurfaceWidget : public QWidget
    {
    public:
        explicit VideoSurfaceWidget(QWidget *parent = nullptr);
        void setFrame(const QImage &img);
        void setKeepAspectRatio(bool keep) { m_keepAspectRatio = keep; update(); }

    protected:
        void paintEvent(QPaintEvent *event) override;

    private:
        QImage frame;
        bool m_keepAspectRatio = true;
    };

    VideoSyncFilePoint VideoSyncPointAdjust(const VideoSyncFilePoint &vsfp) const;
    bool hasActiveVideo() const;
    void updateSplitterSizes();

    enum PlaybackState { None, Playing, Paused };

    Context *context = nullptr;
    bool init = false;

    QWidget *container = nullptr;
    QSplitter *splitter = nullptr;
    VideoSurfaceWidget *videoSurface = nullptr;
    QMediaPlayer *mp = nullptr;
    QVideoSink *videoSink = nullptr;
    QWebEngineView *htmlOverlay = nullptr;
    QWebChannel *m_webChannel = nullptr;
    QPlainTextEdit *sourceEditor = nullptr;
    QTimer *m_renderTimer = nullptr;
    QWidget *configWidget = nullptr;
    QTableWidget *configTable = nullptr;

    QCheckBox *showEditorBtn = nullptr;
    QCheckBox *showConfigBtn = nullptr;
    QCheckBox *showTitleBtn = nullptr;
    QCheckBox *keepAspectRatioBtn = nullptr;

    QString htmlSource;
    QString currentChartConfig;
    bool m_keepAspectRatio = true;

    PlaybackState state = None;
    int curPosition = 1;
    float currentVideoRate = 1.0f;
    double videoSyncTimeAdjustFactor = 1.0;
    double videoSyncDistanceAdjustFactor = 1.0;
};

#endif // _GC_VideoHtmlWindow_h
