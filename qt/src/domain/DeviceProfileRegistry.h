#pragma once

#include "DeviceProfile.h"

namespace Obsbot {

class DeviceProfileRegistry {
public:
    // Lookup profile by OBSBOT raw enum ID and/or model name string
    static DeviceProfile getProfile(int rawEnumId, const QString &modelName = QString());

    // Specific pre-configured baseline profiles
    static DeviceProfile tiny3Profile();
    static DeviceProfile tiny3LiteProfile();
    static DeviceProfile tiny2Profile();
    static DeviceProfile meetProfile();
    static DeviceProfile genericFallbackProfile();
};

} // namespace Obsbot
