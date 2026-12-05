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
    connect(&bus, &EventBus::connectionStateChanged, this, [this](ConnectionState, const DeviceIdentity &) {
        emit capabilitiesChanged();
    });
    if (m_caps) {
        connect(m_caps, &CapabilityService::capabilityChanged, this, &ImageTuningViewModel::capabilitiesChanged);
        connect(m_caps, &CapabilityService::profileChanged, this, &ImageTuningViewModel::capabilitiesChanged);
    }
}

bool ImageTuningViewModel::supportsImageTuning() const {
    return m_caps ? m_caps->isSupported(ControlKey::Brightness) : true;
}

bool ImageTuningViewModel::supportsWhiteBalance() const {
    return m_caps ? m_caps->isSupported(ControlKey::WhiteBalanceMode) : true;
}

bool ImageTuningViewModel::supportsExposure() const {
    return m_caps ? m_caps->isSupported(ControlKey::ExposureAbsolute) : false;
}

bool ImageTuningViewModel::supportsFaceAe() const {
    return m_caps ? m_caps->isSupported(ControlKey::FaceAutoExposure) : false;
}

bool ImageTuningViewModel::supportsHdr() const {
    return m_caps ? m_caps->isSupported(ControlKey::HdrMode) : false;
}

bool ImageTuningViewModel::supportsAntiFlicker() const {
    return m_caps ? m_caps->isSupported(ControlKey::AntiFlicker) : true;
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
    if (telemetry.exposureValid) {
        bool changed = false;
        if (m_autoExposure != telemetry.exposureAuto || m_exposureValue != telemetry.exposureShutter) {
            m_autoExposure = telemetry.exposureAuto;
            m_exposureValue = telemetry.exposureShutter;
            changed = true;
        }
        if (changed) emit exposureChanged();
    }
    if (telemetry.faceAe != m_faceAe && telemetry.faceAe) {
        m_faceAe = telemetry.faceAe;
        emit faceAeChanged();
    }
    if (telemetry.antiFlicker >= 0 && m_antiFlicker != telemetry.antiFlicker) {
        m_antiFlicker = telemetry.antiFlicker;
        emit antiFlickerChanged();
    }
    bool imgChanged = false;
    if (telemetry.brightness >= 0 && m_brightness != telemetry.brightness) {
        m_brightness = telemetry.brightness;
        imgChanged = true;
    }
    if (telemetry.contrast >= 0 && m_contrast != telemetry.contrast) {
        m_contrast = telemetry.contrast;
        imgChanged = true;
    }
    if (telemetry.saturation >= 0 && m_saturation != telemetry.saturation) {
        m_saturation = telemetry.saturation;
        imgChanged = true;
    }
    if (telemetry.sharpness >= 0 && m_sharpness != telemetry.sharpness) {
        m_sharpness = telemetry.sharpness;
        imgChanged = true;
    }
    if (imgChanged) {
        emit imageParamsChanged();
    }

    bool wbChanged = false;
    if (telemetry.wbMode >= 0 && m_wbMode != telemetry.wbMode) {
        m_wbMode = telemetry.wbMode;
        wbChanged = true;
    }
    if (telemetry.wbTemp >= 0 && m_wbTemp != telemetry.wbTemp) {
        m_wbTemp = telemetry.wbTemp;
        wbChanged = true;
    }
    if (wbChanged) {
        emit whiteBalanceChanged();
    }
}

void ImageTuningViewModel::resetDefaults() {
    setImageParam(QStringLiteral("brightness"), 50);
    setImageParam(QStringLiteral("contrast"), 50);
    setImageParam(QStringLiteral("saturation"), 50);
    setImageParam(QStringLiteral("sharpness"), 50);
    setWhiteBalance(0, 5000);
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

void ImageTuningViewModel::setAutoExposure(bool a) {
    setExposure(a, m_exposureValue);
}

void ImageTuningViewModel::setExposureValue(int val) {
    setExposure(m_autoExposure, val);
}

void ImageTuningViewModel::setExposure(bool autoEnabled, int shutterTime) {
    m_autoExposure = autoEnabled;
    m_exposureValue = shutterTime;
    emit exposureChanged();

    if (m_worker) {
        QMetaObject::invokeMethod(m_worker, "cmdSetExposureAbsolute", Qt::QueuedConnection,
                                  Q_ARG(int, shutterTime),
                                  Q_ARG(bool, autoEnabled));
    }
}

void ImageTuningViewModel::setFaceAe(bool on) {
    m_faceAe = on;
    emit faceAeChanged();

    if (m_worker) {
        QMetaObject::invokeMethod(m_worker, "cmdSetFaceAe", Qt::QueuedConnection,
                                  Q_ARG(bool, on));
    }
}

void ImageTuningViewModel::setAntiFlicker(int mode) {
    m_antiFlicker = mode;
    emit antiFlickerChanged();

    if (m_worker) {
        QMetaObject::invokeMethod(m_worker, "cmdSetAntiFlicker", Qt::QueuedConnection,
                                  Q_ARG(int, mode));
    }
}

} // namespace Obsbot
