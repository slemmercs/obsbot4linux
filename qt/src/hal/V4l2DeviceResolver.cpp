#include "V4l2DeviceResolver.h"

#include <QDir>
#include <fcntl.h>
#include <linux/videodev2.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <algorithm>

namespace Obsbot {

static int xioctl(int fh, unsigned long request, void *arg) {
    int r;
    do {
        r = ::ioctl(fh, request, arg);
    } while (r == -1 && errno == EINTR);
    return r;
}

QList<V4l2DeviceNode> V4l2DeviceResolver::enumerateCaptureDevices() {
    QList<V4l2DeviceNode> result;
    QStringList nodes = QDir(QStringLiteral("/dev"))
                            .entryList({QStringLiteral("video*")}, QDir::System | QDir::Files);

    std::sort(nodes.begin(), nodes.end(), [](const QString &a, const QString &b) {
        return a.mid(5).toInt() < b.mid(5).toInt();
    });

    for (const QString &n : nodes) {
        const QString path = QStringLiteral("/dev/") + n;
        const int fd = ::open(path.toLocal8Bit().constData(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) continue;

        v4l2_capability cap{};
        const bool ok = (xioctl(fd, VIDIOC_QUERYCAP, &cap) == 0);
        ::close(fd);
        if (!ok) continue;

        const __u32 caps = (cap.capabilities & V4L2_CAP_DEVICE_CAPS) ? cap.device_caps
                                                                     : cap.capabilities;
        if (!(caps & V4L2_CAP_VIDEO_CAPTURE)) continue;

        V4l2DeviceNode node;
        node.path = path;
        node.cardName = QString::fromLatin1(reinterpret_cast<const char *>(cap.card));
        node.isVideoCapture = true;
        result.append(node);
    }
    return result;
}

QString V4l2DeviceResolver::findObsbotVideoDevice(const QString &filter) {
    const auto list = enumerateCaptureDevices();
    for (const auto &node : list) {
        if (node.cardName.contains(filter, Qt::CaseInsensitive)) {
            return node.path;
        }
    }
    return QString();
}

} // namespace Obsbot
