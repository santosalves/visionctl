#pragma once

#include <QString>
#include <QVector>

// One camera knob, as the driver reports it. Type is "int", "bool" or "menu".
struct CameraControl {
    quint32 id = 0;
    QString key;
    QString type;
    qint64 minimum = 0;
    qint64 maximum = 0;
    qint64 step = 1;
    qint64 def = 0;
    qint64 value = 0;
    bool inactive = false;
    QVector<QPair<qint64, QString>> menu;
};

// The seam between the app and the camera: the real device talks v4l2
// ioctls, the tests an in-memory fake.
class CameraDevice {
public:
    virtual ~CameraDevice() = default;
    virtual bool open() = 0;
    virtual QString cardName() const = 0;
    virtual QVector<CameraControl> controls() = 0;
    virtual bool setValue(quint32 id, qint64 value) = 0;
};
