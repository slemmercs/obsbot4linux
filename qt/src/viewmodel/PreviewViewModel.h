#pragma once

#include <QObject>
#include <QProcess>
#include <QVideoSink>
#include "../PreviewFormats.h"
#include "../Settings.h"

class PreviewEngine;

namespace Obsbot {

class PreviewViewModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
    Q_PROPERTY(bool active READ active NOTIFY activeChanged)
    Q_PROPERTY(bool externalActive READ externalActive NOTIFY externalActiveChanged)
    Q_PROPERTY(bool previewAvailable READ previewAvailable NOTIFY availableChanged)
    Q_PROPERTY(QVideoSink* videoSink READ videoSink WRITE setVideoSink NOTIFY videoSinkChanged)
    Q_PROPERTY(int previewResIndex READ previewResIndex WRITE setPreviewResIndex NOTIFY previewResIndexChanged)
    Q_PROPERTY(QString previewRes READ previewRes NOTIFY previewResIndexChanged)
    Q_PROPERTY(bool previewAutoStart READ previewAutoStart WRITE setPreviewAutoStart NOTIFY previewAutoStartChanged)
    Q_PROPERTY(QString devicePath READ devicePath NOTIFY devicePathChanged)
    Q_PROPERTY(QString unavailableReason READ unavailableReason NOTIFY availableChanged)

public:
    explicit PreviewViewModel(PreviewEngine *engine, QObject *parent = nullptr);
    ~PreviewViewModel() override;

    bool available() const;
    bool active() const;
    bool externalActive() const { return m_previewProc != nullptr; }
    bool previewAvailable() const;

    QVideoSink *videoSink() const;
    void setVideoSink(QVideoSink *sink);

    int previewResIndex() const { return m_previewResIndex; }
    void setPreviewResIndex(int idx);
    QString previewRes() const;

    bool previewAutoStart() const { return m_previewAutoStart; }
    void setPreviewAutoStart(bool on);

    QString devicePath() const;
    QString unavailableReason() const;

    void attachEngine(PreviewEngine *engine);

public slots:
    void start();
    void stop();
    void toggle();

    void launchFallback();
    void stopFallback();

signals:
    void availableChanged();
    void activeChanged();
    void externalActiveChanged();
    void videoSinkChanged();
    void previewResIndexChanged();
    void previewAutoStartChanged();
    void devicePathChanged();
    void logLine(const QString &kind, const QString &message);

private:
    void persist();

    PreviewEngine *m_engine = nullptr;
    QProcess *m_previewProc = nullptr;
    int m_previewResIndex = 1;
    bool m_previewAutoStart = true;
};

} // namespace Obsbot
