#pragma once

#include <QObject>

class PreviewEngine;

namespace Obsbot {

class PreviewViewModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
    Q_PROPERTY(bool active READ active NOTIFY activeChanged)
    Q_PROPERTY(int previewResIndex READ previewResIndex WRITE setPreviewResIndex NOTIFY previewResIndexChanged)
    Q_PROPERTY(QString devicePath READ devicePath NOTIFY devicePathChanged)

public:
    explicit PreviewViewModel(PreviewEngine *engine, QObject *parent = nullptr);

    bool available() const;
    bool active() const;
    int previewResIndex() const { return m_previewResIndex; }
    void setPreviewResIndex(int idx);
    QString devicePath() const;

public slots:
    void start();
    void stop();
    void toggle();

signals:
    void availableChanged();
    void activeChanged();
    void previewResIndexChanged();
    void devicePathChanged();

private:
    PreviewEngine *m_engine = nullptr;
    int m_previewResIndex = 1;
};

} // namespace Obsbot
