#pragma once

#include <QObject>
#include <QVariantList>

#include "cameradevice.h"

class QTimer;

// The camera's state for the window: every control the driver offers, the
// saved profile, and whether custom settings are in charge. The device is
// injected, so the tests drive the same logic against a fake.
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool deviceFound READ deviceFound NOTIFY deviceFoundChanged)
    Q_PROPERTY(QString deviceName READ deviceName NOTIFY deviceFoundChanged)
    Q_PROPERTY(QVariantList controls READ controls NOTIFY controlsChanged)
    Q_PROPERTY(bool enabled READ enabled NOTIFY enabledChanged)
    Q_PROPERTY(bool applyOnLogin READ applyOnLogin NOTIFY applyOnLoginChanged)
    Q_PROPERTY(bool previewEnabled READ previewEnabled WRITE setPreviewEnabled NOTIFY previewEnabledChanged)

public:
    explicit Backend(CameraDevice *device, QObject *parent = nullptr);
    ~Backend() override { delete m_device; }

    bool deviceFound() const { return m_deviceFound; }
    QString deviceName() const { return m_deviceName; }
    QVariantList controls() const { return m_controls; }
    bool enabled() const { return m_enabled; }
    bool applyOnLogin() const { return m_applyOnLogin; }
    bool previewEnabled() const { return m_previewEnabled; }
    void setPreviewEnabled(bool enabled) { if (enabled != m_previewEnabled) { m_previewEnabled = enabled; emit previewEnabledChanged(); } }

    Q_INVOKABLE void setControlValue(quint32 id, qint64 value);
    Q_INVOKABLE void resetToDefaults();
    Q_INVOKABLE void setEnabled(bool enabled);
    Q_INVOKABLE void setApplyOnLogin(bool apply);

    // `visionctl apply` without a window: push the saved profile onto the
    // camera. Shared by the CLI and the autostart entry.
    static bool applySavedProfile(CameraDevice *device, QString *error);

    // Where the profile lives, split out so the CLI and the tests agree.
    static QString profilePath();
    static QString configDir();

signals:
    void deviceFoundChanged();
    void controlsChanged();
    void enabledChanged();
    void applyOnLoginChanged();
    void previewEnabledChanged();

private:
    void refresh();
    void applyValues(const QVariantMap &values);
    void save();
    void loadProfile();
    void writeAutostart();

    CameraDevice *m_device;
    bool m_deviceFound = false;
    QString m_deviceName;
    QVariantList m_controls;
    bool m_enabled = true;
    bool m_applyOnLogin = false;
    bool m_previewEnabled = true;
    QTimer *m_saveTimer;
};
