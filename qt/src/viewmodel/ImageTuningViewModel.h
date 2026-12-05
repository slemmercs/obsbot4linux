#pragma once

#include "../domain/DeviceTypes.h"
#include <QObject>

class CameraWorker;

namespace Obsbot {

class CapabilityService;
class StateReconciler;

class ImageTuningViewModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(int brightness READ brightness WRITE setBrightness NOTIFY imageParamsChanged)
    Q_PROPERTY(int contrast READ contrast WRITE setContrast NOTIFY imageParamsChanged)
    Q_PROPERTY(int saturation READ saturation WRITE setSaturation NOTIFY imageParamsChanged)
    Q_PROPERTY(int sharpness READ sharpness WRITE setSharpness NOTIFY imageParamsChanged)
    Q_PROPERTY(int wbMode READ wbMode WRITE setWbMode NOTIFY whiteBalanceChanged)
    Q_PROPERTY(int wbTemp READ wbTemp WRITE setWbTemp NOTIFY whiteBalanceChanged)
    Q_PROPERTY(bool hdrOn READ hdrOn WRITE setHdr NOTIFY hdrChanged)
    Q_PROPERTY(bool hdrSupported READ hdrSupported NOTIFY capabilitiesChanged)
    Q_PROPERTY(bool autoExposure READ autoExposure WRITE setAutoExposure NOTIFY exposureChanged)
    Q_PROPERTY(int exposureValue READ exposureValue WRITE setExposureValue NOTIFY exposureChanged)
    Q_PROPERTY(int exposureMin READ exposureMin CONSTANT)
    Q_PROPERTY(int exposureMax READ exposureMax CONSTANT)
    Q_PROPERTY(bool faceAe READ faceAe WRITE setFaceAe NOTIFY faceAeChanged)
    Q_PROPERTY(int antiFlicker READ antiFlicker WRITE setAntiFlicker NOTIFY antiFlickerChanged)
    Q_PROPERTY(bool supportsImageTuning READ supportsImageTuning NOTIFY capabilitiesChanged)
    Q_PROPERTY(bool supportsWhiteBalance READ supportsWhiteBalance NOTIFY capabilitiesChanged)
    Q_PROPERTY(bool supportsExposure READ supportsExposure NOTIFY capabilitiesChanged)
    Q_PROPERTY(bool supportsFaceAe READ supportsFaceAe NOTIFY capabilitiesChanged)
    Q_PROPERTY(bool supportsHdr READ supportsHdr NOTIFY capabilitiesChanged)
    Q_PROPERTY(bool supportsAntiFlicker READ supportsAntiFlicker NOTIFY capabilitiesChanged)

public:
    explicit ImageTuningViewModel(CameraWorker *worker,
                                  StateReconciler *reconciler,
                                  CapabilityService *caps,
                                  QObject *parent = nullptr);

    int brightness() const { return m_brightness; }
    void setBrightness(int v);

    int contrast() const { return m_contrast; }
    void setContrast(int v);

    int saturation() const { return m_saturation; }
    void setSaturation(int v);

    int sharpness() const { return m_sharpness; }
    void setSharpness(int v);

    int wbMode() const { return m_wbMode; }
    void setWbMode(int m);

    int wbTemp() const { return m_wbTemp; }
    void setWbTemp(int t);

    bool hdrOn() const { return m_hdrOn; }
    void setHdr(bool on);

    bool hdrSupported() const { return m_hdrSupported; }
    bool autoExposure() const { return m_autoExposure; }
    void setAutoExposure(bool a);

    int exposureValue() const { return m_exposureValue; }
    void setExposureValue(int val);

    int exposureMin() const { return 10; }
    int exposureMax() const { return 42; }

    bool faceAe() const { return m_faceAe; }
    void setFaceAe(bool on);

    int antiFlicker() const { return m_antiFlicker; }
    void setAntiFlicker(int mode);

    bool supportsImageTuning() const;
    bool supportsWhiteBalance() const;
    bool supportsExposure() const;
    bool supportsFaceAe() const;
    bool supportsHdr() const;
    bool supportsAntiFlicker() const;

public slots:
    void setImageParam(const QString &param, int value);
    void setWhiteBalance(int mode, int tempK);
    void setExposure(bool autoEnabled, int shutterTime);
    void resetDefaults();

signals:
    void imageParamsChanged();
    void whiteBalanceChanged();
    void exposureChanged();
    void faceAeChanged();
    void hdrChanged();
    void antiFlickerChanged();
    void capabilitiesChanged();

private slots:
    void onTelemetryReceived(const Obsbot::DeviceTelemetry &telemetry);

private:
    CameraWorker *m_worker = nullptr;
    StateReconciler *m_reconciler = nullptr;
    CapabilityService *m_caps = nullptr;

    int m_brightness = 50;
    int m_contrast = 50;
    int m_saturation = 50;
    int m_sharpness = 50;
    int m_wbMode = 0;
    int m_wbTemp = 5000;
    bool m_hdrOn = false;
    bool m_hdrSupported = false;
    bool m_autoExposure = true;
    int m_exposureValue = 33;
    bool m_faceAe = true;
    int m_antiFlicker = 3;
};

} // namespace Obsbot
