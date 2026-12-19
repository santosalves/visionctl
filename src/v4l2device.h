#pragma once

#include "cameradevice.h"

// Talks to a USB webcam through the kernel's v4l2 control interface. With no
// path hint it scans /dev/video* for a HyperX camera.
class V4l2Device : public CameraDevice {
public:
    explicit V4l2Device(const QString &path = QString());
    ~V4l2Device() override;

    bool open() override;
    QString cardName() const override { return m_card; }
    QVector<CameraControl> controls() override;
    bool setValue(quint32 id, qint64 value) override;

private:
    bool getValue(quint32 id, qint64 *value);

    QString m_path;
    QString m_card;
    int m_fd = -1;
};
