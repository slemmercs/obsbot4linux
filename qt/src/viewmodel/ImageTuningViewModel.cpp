#include "ImageTuningViewModel.h"
#include "../CameraWorker.h"
#include "../service/CapabilityService.h"
#include "../service/EventBus.h"
#include "../service/StateReconciler.h"
#include <QMetaObject>

namespace Obsbot {

ImageTuningViewModel::ImageTuningViewModel(CameraWorker *worker,
                                           StateReconciler *reconciler,
                                           CapabilityService *caps,
                                           QObject *parent)
    : QObject(parent),
      m_worker(worker),
      m_reconciler(reconciler),
      m_caps(caps) {
    auto &bus = EventBus::instance();
    connect(&bus, &EventBus::telemetryReceived, this, &ImageTuningViewModel::onTelemetryReceived);
    if (m_caps) {
        connect(m_caps, &CapabilityService::capabilityChanged, this, &ImageTuningViewModel::capabilitiesChanged);
    }
}

bool ImageTuningViewModel::supportsImageTuning() const {
    return m_caps ? m_caps->isSupported(ControlKey::Brightness) : true;
}

bool ImageTuningViewModel::supportsWhiteBalance() const {
    return m_caps ? m_caps->isSupported(ControlKey::WhiteBalanceMode) : true;
}

bool ImageTuningViewModel::supportsHdr() const {
    return m_caps ? m_caps->isSupported(ControlKey::HdrMode) : false;
}

void ImageTuningViewModel::onTelemetryReceived(const DeviceTelemetry &telemetry) {
    if (m_hdrOn != telemetry.hdrActive) {
        m_hdrOn = telemetry.hdrActive;
        emit hdrChanged();
    }
    if (m_hdrSupported != telemetry.hdrSupported) {
        m_hdrSupported = telemetry.hdrSupported;
        emit capabilitiesChanged();
    }
}

void ImageTuningViewModel::setBrightness(int v) { setImageParam(QStringLiteral("brightness"), v); }
void ImageTuningViewModel::setContrast(int v)   { setImageParam(QStringLiteral("contrast"), v); }
void ImageTuningViewModel::setSaturation(int v) { setImageParam(QStringLiteral("saturation"), v); }
void ImageTuningViewModel::setSharpness(int v)  { setImageParam(QStringLiteral("sharpness"), v); }

void ImageTuningViewModel::setImageParam(const QString &param, int value) {
    if (param == QLatin1String("brightness")) m_brightness = value;
    else if (param == QLatin1String("contrast")) m_contrast = value;
    else if (param == QLatin1String("saturation")) m_saturation = value;
    else if (param == QLatin1String("sharpness")) m_sharpness = value;
    emit imageParamsChanged();

    if (m_worker) {
        QMetaObject::invokeMethod(m_worker, "cmdSetImage", Qt::QueuedConnection,
                                  Q_ARG(QString, param),
                                  Q_ARG(int, value));
    }
}

void ImageTuningViewModel::setWbMode(int m) {
    setWhiteBalance(m, m_wbTemp);
}

void ImageTuningViewModel::setWbTemp(int t) {
    setWhiteBalance(m_wbMode, t);
}

void ImageTuningViewModel::setWhiteBalance(int mode, int tempK) {
    m_wbMode = mode;
    m_wbTemp = tempK;
    emit whiteBalanceChanged();

    if (m_worker) {
        QMetaObject::invokeMethod(m_worker, "cmdSetWhiteBalance", Qt::QueuedConnection,
                                  Q_ARG(int, mode),
                                  Q_ARG(int, tempK));
    }
}

void ImageTuningViewModel::setHdr(bool on) {
    m_hdrOn = on;
    emit hdrChanged();

    if (m_worker) {
        QMetaObject::invokeMethod(m_worker, "cmdSetHdr", Qt::QueuedConnection,
                                  Q_ARG(bool, on));
    }
}

} // namespace Obsbot
