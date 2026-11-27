#pragma once

#include <QString>
#include <QStringList>

namespace Obsbot {

struct V4l2DeviceNode {
    QString path;       // e.g. "/dev/video0"
    QString cardName;   // e.g. "OBSBOT Tiny 3 Lite"
    bool isVideoCapture = false;
};

class V4l2DeviceResolver {
public:
    // Resolves the primary OBSBOT video capture node (e.g. "/dev/video0")
    // Returns empty QString if no matching OBSBOT capture device is present.
    static QString findObsbotVideoDevice(const QString &filter = QStringLiteral("OBSBOT"));

    // Enumerates all video capture devices on the system
    static QList<V4l2DeviceNode> enumerateCaptureDevices();
};

} // namespace Obsbot
