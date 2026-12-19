import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtMultimedia

ApplicationWindow {
    id: win
    width: 1120
    height: 720
    minimumWidth: 760
    minimumHeight: 480
    visible: true
    title: "Vision Control"
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft

    // The driver's keys as the window knows them. Anything it doesn't know
    // still shows, titled from its key.
    function controlLabel(key) {
        const labels = {
            "brightness": qsTr("Brightness"),
            "contrast": qsTr("Contrast"),
            "saturation": qsTr("Saturation"),
            "sharpness": qsTr("Sharpness"),
            "gain": qsTr("Gain"),
            "backlight_compensation": qsTr("Backlight compensation"),
            "white_balance_automatic": qsTr("Automatic white balance"),
            "white_balance_temperature": qsTr("White balance temperature"),
            "power_line_frequency": qsTr("Power line frequency"),
            "auto_exposure": qsTr("Auto exposure"),
            "exposure_time_absolute": qsTr("Exposure time"),
            "exposure_dynamic_framerate": qsTr("Dynamic framerate"),
            "pan_absolute": qsTr("Pan"),
            "tilt_absolute": qsTr("Tilt"),
            "zoom_absolute": qsTr("Zoom"),
            "focus_absolute": qsTr("Focus"),
            "focus_automatic_continuous": qsTr("Autofocus")
        };
        if (labels[key])
            return labels[key];
        const words = key.split("_");
        for (let i = 0; i < words.length; ++i)
            words[i] = words[i].charAt(0).toUpperCase() + words[i].slice(1);
        return words.join(" ");
    }

    // Picture knobs live in the user control class (0x0098xxxx); framing and
    // exposure in the camera class (0x009axxxx).
    function sectionFor(control) {
        return control.id < 0x009a0000 ? qsTr("Picture") : qsTr("Framing and exposure");
    }

    function controlsIn(section) {
        const found = [];
        for (const control of backend.controls)
            if (sectionFor(control) === section)
                found.push(control);
        return found;
    }

    Shortcut { sequence: "?"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Q"; onActivated: Qt.quit() }
    Shortcut { sequence: "Space"; onActivated: backend.setEnabled(!backend.enabled) }
    Shortcut { sequence: "P"; onActivated: backend.previewEnabled = !backend.previewEnabled }
    Shortcut { sequence: "R"; onActivated: backend.resetToDefaults() }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        RowLayout {
            anchors.fill: parent
            anchors.margins: 16
            spacing: 16

            // The live picture, letterboxed inside its pane. Kept in a
            // Loader: starting Qt Multimedia costs about two seconds while
            // it probes hardware decoders, so the window opens first.
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: "black"
                radius: theme.radius
                clip: true

                Loader {
                    id: preview
                    anchors.fill: parent
                    active: backend.deviceFound && backend.previewEnabled

                    sourceComponent: Item {
                        MediaDevices { id: devices }

                        CaptureSession {
                            camera: Camera {
                                id: camera
                                // The HyperX among the machine's inputs, or
                                // the default when it's the only one.
                                cameraDevice: {
                                    for (const input of devices.videoInputs)
                                        if (input.description.indexOf("HyperX") !== -1)
                                            return input;
                                    return devices.defaultVideoInput;
                                }
                                Component.onCompleted: start()
                            }
                            videoOutput: output
                        }

                        VideoOutput {
                            id: output
                            anchors.fill: parent
                            fillMode: VideoOutput.PreserveAspectFit
                        }
                    }
                }

                Label {
                    anchors.centerIn: parent
                    visible: !preview.active
                    text: backend.deviceFound ? qsTr("Preview off") : qsTr("No HyperX camera found")
                    color: "#ffffff"
                }
            }

            // The controls, in sections, scrolling when the window is short.
            Rectangle {
                Layout.preferredWidth: 380
                Layout.fillHeight: true
                color: Qt.lighter(theme.background, theme.light ? 0.97 : 1.12)
                radius: theme.radius

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 12

                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            text: qsTr("Custom settings")
                            font.bold: true
                            Layout.fillWidth: true
                        }
                        Switch {
                            id: enabledSwitch
                            objectName: "enabledSwitch"
                            checked: backend.enabled
                            Material.roundedScale: theme.radius
                            onToggled: backend.setEnabled(checked)
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            text: qsTr("Apply settings at login")
                            Layout.fillWidth: true
                        }
                        Switch {
                            id: loginSwitch
                            objectName: "loginSwitch"
                            checked: backend.applyOnLogin
                            Material.roundedScale: theme.radius
                            onToggled: backend.setApplyOnLogin(checked)
                        }
                    }

                    Button {
                        id: resetButton
                        objectName: "resetButton"
                        Layout.fillWidth: true
                        text: qsTr("Reset to factory defaults")
                        highlighted: true
                        enabled: backend.deviceFound && backend.enabled
                        Material.roundedScale: theme.radius
                        focusPolicy: Qt.NoFocus
                        onClicked: backend.resetToDefaults()
                        contentItem: Label {
                            text: resetButton.text
                            font: resetButton.font
                            color: theme.accentForeground
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }

                    ScrollView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true

                        ColumnLayout {
                            width: parent.width
                            spacing: 4

                            Repeater {
                                model: [qsTr("Picture"), qsTr("Framing and exposure")]

                                delegate: ColumnLayout {
                                    required property string modelData
                                    Layout.fillWidth: true
                                    spacing: 4
                                    visible: win.controlsIn(modelData).length > 0

                                    Label {
                                        Layout.topMargin: 8
                                        text: modelData
                                        font.bold: true
                                        color: theme.accent
                                    }

                                    Repeater {
                                        model: win.controlsIn(modelData)

                                        delegate: ColumnLayout {
                                            required property var modelData
                                            Layout.fillWidth: true
                                            spacing: 0
                                            enabled: !modelData.inactive
                                            opacity: enabled ? 1.0 : 0.45

                                            RowLayout {
                                                Layout.fillWidth: true
                                                Label {
                                                    objectName: "label_" + modelData.key
                                                    text: win.controlLabel(modelData.key)
                                                    Layout.fillWidth: true
                                                }
                                                Switch {
                                                    visible: modelData.type === "bool"
                                                    objectName: "switch_" + modelData.key
                                                    checked: modelData.value
                                                    Material.roundedScale: theme.radius
                                                    onToggled: backend.setControlValue(modelData.id, checked ? 1 : 0)
                                                }
                                                Label {
                                                    visible: modelData.type === "int"
                                                    text: Math.round(slider.value)
                                                    color: theme.accent
                                                }
                                            }

                                            Slider {
                                                id: slider
                                                visible: modelData.type === "int"
                                                Layout.fillWidth: true
                                                objectName: "slider_" + modelData.key
                                                from: modelData.minimum
                                                to: modelData.maximum
                                                stepSize: modelData.step
                                                value: modelData.value
                                                Material.roundedScale: theme.radius
                                                onMoved: backend.setControlValue(modelData.id, value)
                                            }

                                            ComboBox {
                                                visible: modelData.type === "menu"
                                                Layout.fillWidth: true
                                                objectName: "combo_" + modelData.key
                                                model: modelData.menuItems
                                                textRole: "label"
                                                valueRole: "value"
                                                Material.roundedScale: theme.radius
                                                Component.onCompleted: {
                                                    for (let i = 0; i < modelData.menuItems.length; ++i)
                                                        if (modelData.menuItems[i].value === modelData.value)
                                                            currentIndex = i;
                                                }
                                                onActivated: backend.setControlValue(modelData.id, currentValue)
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 24
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }

        ColumnLayout {
            spacing: 8
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Repeater {
                model: [
                    { keys: "Space", action: qsTr("Toggle custom settings") },
                    { keys: "P", action: qsTr("Show or hide the preview") },
                    { keys: "R", action: qsTr("Reset to factory defaults") },
                    { keys: "?", action: qsTr("Show or hide the shortcuts") },
                    { keys: "Q", action: qsTr("Quit") }
                ]
                delegate: RowLayout {
                    required property var modelData
                    spacing: 24

                    Label {
                        Layout.preferredWidth: 64
                        text: modelData.keys
                        color: theme.accent
                        font.bold: true
                    }
                    Label { text: modelData.action }
                }
            }
        }
    }
}
