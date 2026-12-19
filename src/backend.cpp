#include "backend.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>

namespace {

// v4l2 keys are driver strings like "white_balance_temperature"; the profile
// keeps them as they are so a future camera's extra knobs survive a save.
QVariantMap readValues(const QJsonObject &profile) {
    return profile.value("values").toObject().toVariantMap();
}

} // namespace

Backend::Backend(CameraDevice *device, QObject *parent) : QObject(parent), m_device(device) {

    m_saveTimer = new QTimer(this);
    m_saveTimer->setSingleShot(true);
    m_saveTimer->setInterval(400);
    connect(m_saveTimer, &QTimer::timeout, this, &Backend::save);

    loadProfile();
    m_deviceFound = m_device->open();
    if (m_deviceFound) {
        m_deviceName = m_device->cardName();
        if (m_enabled) {
            QFile file(profilePath());
            if (file.open(QIODevice::ReadOnly))
                applyValues(readValues(QJsonDocument::fromJson(file.readAll()).object()));
        }
        refresh();
    }
}

QString Backend::configDir() {
    return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + "/visionctl";
}

QString Backend::profilePath() {
    return configDir() + "/profile.json";
}

void Backend::loadProfile() {
    QFile file(profilePath());
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonObject profile = QJsonDocument::fromJson(file.readAll()).object();
    m_enabled = !profile.contains("enabled") || profile.value("enabled").toBool();
    m_applyOnLogin = profile.value("applyOnLogin").toBool();
}

void Backend::applyValues(const QVariantMap &values) {
    for (const CameraControl &control : m_device->controls()) {
        if (values.contains(control.key))
            m_device->setValue(control.id, values.value(control.key).toLongLong());
    }
}

bool Backend::applySavedProfile(CameraDevice *device, QString *error) {
    QFile file(profilePath());
    if (!file.open(QIODevice::ReadOnly)) {
        *error = QStringLiteral("no saved profile at %1").arg(profilePath());
        return false;
    }
    const QJsonObject profile = QJsonDocument::fromJson(file.readAll()).object();
    if (profile.contains("enabled") && !profile.value("enabled").toBool()) {
        // Disabled means the camera keeps its factory state; applying would
        // re-impose what the user turned off.
        return true;
    }
    if (!device->open()) {
        *error = QStringLiteral("camera not found");
        return false;
    }
    const QVariantMap values = readValues(profile);
    for (const CameraControl &control : device->controls())
        if (values.contains(control.key))
            device->setValue(control.id, values.value(control.key).toLongLong());
    return true;
}

void Backend::refresh() {
    QVariantList list;
    for (const CameraControl &control : m_device->controls()) {
        QVariantMap menu;
        QVariantList items;
        for (const auto &entry : control.menu)
            items.append(QVariantMap{{"value", entry.first}, {"label", entry.second}});
        list.append(QVariantMap{
            {"id", control.id},       {"key", control.key},         {"type", control.type},
            {"minimum", control.minimum}, {"maximum", control.maximum}, {"step", control.step},
            {"value", control.value}, {"inactive", control.inactive || !m_enabled},
            {"menuItems", items},
        });
    }
    // A change in values alone doesn't rebuild the model: the window's
    // delegates would be recreated under the user's thumb mid-drag. Only
    // structure, ranges and inactive flags count; the controls themselves
    // show what the user is doing.
    auto withoutValues = [](const QVariantList &controls) {
        QVariantList stripped;
        for (const QVariant &entry : controls) {
            QVariantMap map = entry.toMap();
            map.remove("value");
            stripped.append(map);
        }
        return stripped;
    };
    if (m_controls.isEmpty() || withoutValues(list) != withoutValues(m_controls)) {
        m_controls = list;
        emit controlsChanged();
    } else {
        m_controls = list;
    }
}

void Backend::setControlValue(quint32 id, qint64 value) {
    if (!m_deviceFound || !m_enabled)
        return;
    m_device->setValue(id, value);
    // A mode switch (auto exposure, autofocus) idles the manual knobs behind
    // it, so every set re-reads the camera.
    refresh();
    m_saveTimer->start();
}

void Backend::resetToDefaults() {
    if (!m_deviceFound)
        return;
    for (const CameraControl &control : m_device->controls())
        m_device->setValue(control.id, control.def);
    refresh();
    m_saveTimer->start();
}

void Backend::setEnabled(bool enabled) {
    if (enabled == m_enabled)
        return;
    m_enabled = enabled;
    emit enabledChanged();
    if (m_deviceFound) {
        if (enabled) {
            QFile file(profilePath());
            const QJsonObject profile = file.open(QIODevice::ReadOnly)
                ? QJsonDocument::fromJson(file.readAll()).object()
                : QJsonObject();
            applyValues(readValues(profile));
        } else {
            resetToDefaults();
        }
        refresh();
    }
    save();
}

void Backend::setApplyOnLogin(bool apply) {
    if (apply == m_applyOnLogin)
        return;
    m_applyOnLogin = apply;
    emit applyOnLoginChanged();
    writeAutostart();
    save();
}

void Backend::writeAutostart() {
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + "/autostart";
    const QString path = dir + "/visionctl-apply.desktop";
    if (!m_applyOnLogin) {
        QFile::remove(path);
        return;
    }
    QDir().mkpath(dir);
    QSaveFile file(path);
    if (file.open(QIODevice::WriteOnly)) {
        file.write("[Desktop Entry]\nType=Application\nName=Vision Control Apply\n"
                   "Exec=visionctl apply\nTerminal=false\nX-GNOME-Autostart-enabled=true\n");
        file.commit();
    }
}

void Backend::save() {
    // Disabled leaves the camera at its factory state, but the tuned values
    // are the whole point of the profile: keep the file's copy rather than
    // saving the defaults the camera now shows.
    QJsonObject values;
    if (m_deviceFound && m_enabled) {
        for (const CameraControl &control : m_device->controls())
            values.insert(control.key, static_cast<double>(control.value));
    } else {
        QFile file(profilePath());
        if (file.open(QIODevice::ReadOnly))
            values = QJsonDocument::fromJson(file.readAll()).object().value("values").toObject();
    }
    QDir().mkpath(configDir());
    QJsonObject profile;
    profile.insert("enabled", m_enabled);
    profile.insert("applyOnLogin", m_applyOnLogin);
    profile.insert("values", values);
    QSaveFile file(profilePath());
    if (file.open(QIODevice::WriteOnly)) {
        file.write(QJsonDocument(profile).toJson(QJsonDocument::Compact));
        file.commit();
    }
}
