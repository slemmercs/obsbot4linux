#include "PreviewViewModel.h"
#include "../PreviewEngine.h"

namespace Obsbot {

PreviewViewModel::PreviewViewModel(PreviewEngine *engine, QObject *parent)
    : QObject(parent),
      m_engine(engine) {
    if (m_engine) {
        connect(m_engine, &PreviewEngine::availabilityChanged, this, &PreviewViewModel::availableChanged);
        connect(m_engine, &PreviewEngine::availabilityChanged, this, &PreviewViewModel::devicePathChanged);
        connect(m_engine, &PreviewEngine::activeChanged, this, &PreviewViewModel::activeChanged);
    }
}

bool PreviewViewModel::available() const {
    return m_engine ? m_engine->available() : false;
}

bool PreviewViewModel::active() const {
    return m_engine ? m_engine->active() : false;
}

QString PreviewViewModel::devicePath() const {
    return m_engine ? m_engine->devPath() : QString();
}

void PreviewViewModel::setPreviewResIndex(int idx) {
    if (m_previewResIndex != idx) {
        m_previewResIndex = idx;
        emit previewResIndexChanged();
    }
}

void PreviewViewModel::start() {
    if (m_engine && !m_engine->active()) {
        m_engine->start();
    }
}

void PreviewViewModel::stop() {
    if (m_engine && m_engine->active()) {
        m_engine->stop();
    }
}

void PreviewViewModel::toggle() {
    if (active()) {
        stop();
    } else {
        start();
    }
}

} // namespace Obsbot
