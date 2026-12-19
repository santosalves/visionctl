#include "v4l2device.h"

#include <QDir>
#include <QRegularExpression>

#include <fcntl.h>
#include <linux/videodev2.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <cstring>

V4l2Device::V4l2Device(const QString &path) : m_path(path) {}

V4l2Device::~V4l2Device() {
    if (m_fd >= 0)
        ::close(m_fd);
}

bool V4l2Device::open() {
    QStringList candidates;
    if (!m_path.isEmpty()) {
        candidates << m_path;
    } else {
        // Metadata nodes share the camera's USB interface but carry no
        // controls, so every node is tried until one answers.
        const QDir dev("/dev");
        for (const QString &entry : dev.entryList({"video*"}, QDir::System, QDir::Name))
            candidates << ("/dev/" + entry);
    }

    for (const QString &path : candidates) {
        const int fd = ::open(path.toLocal8Bit().constData(), O_RDWR | O_CLOEXEC);
        if (fd < 0)
            continue;
        v4l2_capability cap{};
        if (::ioctl(fd, VIDIOC_QUERYCAP, &cap) == 0 && (cap.device_caps & V4L2_CAP_VIDEO_CAPTURE)) {
            const QString card = QString::fromUtf8(reinterpret_cast<const char *>(cap.card)).trimmed();
            if (!m_path.isEmpty() || card.contains("HyperX", Qt::CaseInsensitive)) {
                m_fd = fd;
                m_card = card;
                return true;
            }
        }
        ::close(fd);
    }
    return false;
}

bool V4l2Device::getValue(quint32 id, qint64 *value) {
    v4l2_ext_control control{};
    control.id = id;
    v4l2_ext_controls controls{};
    controls.which = V4L2_CTRL_WHICH_CUR_VAL;
    controls.count = 1;
    controls.controls = &control;
    if (::ioctl(m_fd, VIDIOC_G_EXT_CTRLS, &controls) < 0)
        return false;
    *value = control.value;
    return true;
}

bool V4l2Device::setValue(quint32 id, qint64 value) {
    v4l2_ext_control control{};
    control.id = id;
    control.value = value;
    v4l2_ext_controls controls{};
    controls.which = V4L2_CTRL_WHICH_CUR_VAL;
    controls.count = 1;
    controls.controls = &control;
    return ::ioctl(m_fd, VIDIOC_S_EXT_CTRLS, &controls) == 0;
}

QVector<CameraControl> V4l2Device::controls() {
    QVector<CameraControl> found;
    v4l2_queryctrl query{};
    query.id = V4L2_CTRL_FLAG_NEXT_CTRL;
    while (::ioctl(m_fd, VIDIOC_QUERYCTRL, &query) == 0) {
        const quint32 id = query.id;
        if (!(query.flags & V4L2_CTRL_FLAG_DISABLED)
            && (query.type == V4L2_CTRL_TYPE_INTEGER || query.type == V4L2_CTRL_TYPE_BOOLEAN
                || query.type == V4L2_CTRL_TYPE_MENU)
            && !(query.flags & V4L2_CTRL_FLAG_READ_ONLY)) {
            CameraControl control;
            control.id = id;
            // "White Balance, Automatic" becomes "white_balance_automatic": the
            // key the profile and the window's labels are written in.
            QString key = QString::fromUtf8(reinterpret_cast<const char *>(query.name)).toLower();
            key.replace(QRegularExpression("[^a-z0-9]+"), "_");
            control.key = key;
            control.type = query.type == V4L2_CTRL_TYPE_BOOLEAN ? "bool" : query.type == V4L2_CTRL_TYPE_MENU ? "menu" : "int";
            control.minimum = query.minimum;
            control.maximum = query.maximum;
            control.step = query.step ? query.step : 1;
            control.def = query.default_value;
            control.inactive = query.flags & V4L2_CTRL_FLAG_INACTIVE;
            getValue(id, &control.value);
            if (query.type == V4L2_CTRL_TYPE_MENU) {
                for (qint64 index = query.minimum; index <= query.maximum; ++index) {
                    v4l2_querymenu menu{};
                    menu.id = id;
                    menu.index = index;
                    if (::ioctl(m_fd, VIDIOC_QUERYMENU, &menu) == 0)
                        control.menu.append({index, QString::fromUtf8(reinterpret_cast<const char *>(menu.name)).trimmed()});
                }
            }
            found.append(control);
        }
        // The ioctl itself advances id to the control it found; the flags
        // ask for the one after it.
        query.id |= V4L2_CTRL_FLAG_NEXT_CTRL;
    }
    return found;
}
