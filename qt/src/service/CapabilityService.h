#pragma once

#include "../domain/DeviceProfile.h"
#include "../domain/DeviceTypes.h"
#include <QObject>
#include <QMap>

namespace Obsbot {

class CapabilityService : public QObject {
    Q_OBJECT
public:
    explicit CapabilityService(const QString &configFilePath = QString(), QObject *parent = nullptr);

    void setDevice(const DeviceIdentity &identity, const DeviceProfile &profile);
    void setDeviceProfile(const DeviceProfile &profile);

    bool isSupported(ControlKey key) const;
    void downgrade(ControlKey key, const QString &reason);
    void resetOverrides();

    const DeviceProfile &profile() const { return m_profile; }
    QString deviceKey() const { return m_identity.storageKey(); }

signals:
    void capabilityChanged(Obsbot::ControlKey key, bool supported);
    void profileChanged();

private:
    void loadOverrides();
    void saveOverrides();

    QString m_configFilePath;
    DeviceIdentity m_identity;
    DeviceProfile m_profile;
    QMap<ControlKey, bool> m_overrides;
};

} // namespace Obsbot
