import QtQuick
import QtQml
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 480
    height: 560
    minimumWidth: 440
    minimumHeight: 480
    visible: true
    title: "Scry"
    color: "#0e0e10"

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property bool helpVisible: false
    readonly property bool canOpen: backend.phones.length > 0 && backend.phase !== "opening"

    readonly property string statusLine: {
        var language = translator.language
        switch (backend.phase) {
        case "scanning":
            return qsTr("Looking for phones…")
        case "empty":
            return qsTr("No wireless debugging phones found.")
        case "choose":
            return qsTr("Choose a phone")
        case "opening":
            return qsTr("Connecting to %1").arg(backend.targetName)
        case "opened":
            return qsTr("Opened %1").arg(backend.targetName)
        case "missing":
            return backend.missingTool === "scrcpy" ? qsTr("scrcpy is not installed.") : qsTr("adb is not installed.")
        case "failed":
            if (backend.failure === "start")
                return qsTr("Could not start scrcpy.")
            if (backend.failure === "services")
                return qsTr("Could not read adb services.")
            return qsTr("Could not connect to %1.").arg(backend.targetName)
        default:
            return ""
        }
    }

    Shortcut { sequence: "?"; context: Qt.ApplicationShortcut; onActivated: win.helpVisible = !win.helpVisible }
    Shortcut { sequence: "Q"; context: Qt.ApplicationShortcut; onActivated: Qt.quit() }
    Shortcut { sequence: "Space"; context: Qt.ApplicationShortcut; onActivated: backend.primaryAction() }
    Shortcut { sequence: "R"; context: Qt.ApplicationShortcut; onActivated: backend.scan() }
    Shortcut { sequence: "Return"; context: Qt.ApplicationShortcut; onActivated: backend.openSelected() }
    Shortcut { sequence: "Enter"; context: Qt.ApplicationShortcut; onActivated: backend.openSelected() }
    Shortcut { sequence: "Up"; context: Qt.ApplicationShortcut; onActivated: backend.selectPrevious() }
    Shortcut { sequence: "K"; context: Qt.ApplicationShortcut; onActivated: backend.selectPrevious() }
    Shortcut { sequence: "Down"; context: Qt.ApplicationShortcut; onActivated: backend.selectNext() }
    Shortcut { sequence: "J"; context: Qt.ApplicationShortcut; onActivated: backend.selectNext() }

    // Repeater only parents Items, and Shortcut is not one, so the number
    // keys are created with Instantiator.
    Instantiator {
        model: 9
        delegate: Shortcut {
            required property int index
            sequence: (index + 1).toString()
            context: Qt.ApplicationShortcut
            onActivated: backend.openIndex(index)
        }
    }

    component ActionButton: Rectangle {
        id: button
        property string label
        property bool primary: false
        signal clicked()
        property bool hovered: false

        Layout.preferredHeight: 40
        Layout.preferredWidth: labelText.implicitWidth + 32
        radius: Math.min(4, theme.radius)
        color: primary ? theme.accent : (hovered ? "#2a2a31" : "#1c1c22")

        Text {
            id: labelText
            anchors.centerIn: parent
            text: button.label
            color: button.primary ? theme.accentForeground : "#f4f4f5"
            font.pixelSize: 14
        }

        HoverHandler { onHoveredChanged: button.hovered = hovered }
        MouseArea { anchors.fill: parent; onClicked: button.clicked() }
    }

    component KeyHint: Row {
        property string keys
        property string label
        spacing: 6

        Text {
            text: keys
            color: theme.accent
            font.pixelSize: 12
            font.bold: true
        }
        Text {
            text: label
            color: "#8d8d96"
            font.pixelSize: 12
        }
    }

    // Right-to-left languages mirror the window; the Translator sets the
    // application's layout direction.
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        Rectangle {
            anchors.top: parent.top
            width: parent.width
            height: 2
            color: theme.accent
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 24
            anchors.topMargin: 22
            spacing: 14

            RowLayout {
                Layout.fillWidth: true

                Text {
                    text: "Scry"
                    color: "#f7f7f8"
                    font.pixelSize: 28
                    font.bold: true
                }

                Item { Layout.fillWidth: true }

                Text {
                    visible: backend.phones.length > 0
                    text: {
                        var language = translator.language
                        return qsTr("%n phones", "", backend.phones.length)
                    }
                    color: "#8d8d96"
                    font.pixelSize: 13
                }

                BusyIndicator {
                    running: backend.phase === "scanning"
                    visible: running
                    implicitWidth: 22
                    implicitHeight: 22
                }
            }

            Text {
                text: qsTr("Wireless debugging")
                color: "#8d8d96"
                font.pixelSize: 12
                font.capitalization: Font.AllUppercase
            }

            Text {
                id: statusText
                objectName: "statusLine"
                Layout.fillWidth: true
                Layout.preferredWidth: 200
                text: win.statusLine
                color: "#f4f4f5"
                font.pixelSize: 16
                wrapMode: Text.WordWrap
            }

            Text {
                visible: backend.detail.length > 0
                Layout.fillWidth: true
                Layout.preferredWidth: 200
                text: backend.detail
                color: "#e7b6b0"
                font.pixelSize: 13
                font.family: "monospace"
                wrapMode: Text.WordWrap
            }

            Text {
                visible: backend.phase === "empty"
                Layout.fillWidth: true
                Layout.preferredWidth: 200
                text: qsTr("Turn on wireless debugging, then scan again.")
                color: "#8d8d96"
                font.pixelSize: 14
                wrapMode: Text.WordWrap
            }

            ListView {
                id: phoneList
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(contentHeight, 300)
                visible: backend.phones.length > 0
                clip: true
                spacing: 8
                boundsBehavior: Flickable.StopAtBounds
                keyNavigationEnabled: false
                model: backend.phones
                currentIndex: backend.selected
                onCurrentIndexChanged: positionViewAtIndex(currentIndex, ListView.Contain)

                delegate: PhoneRow {
                    width: phoneList.width
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 10

                ActionButton {
                    primary: true
                    label: qsTr("Open")
                    visible: win.canOpen
                    onClicked: backend.openSelected()
                }

                ActionButton {
                    label: qsTr("Scan again")
                    visible: backend.phase !== "opening" && backend.phase !== "scanning"
                    onClicked: backend.scan()
                }
            }

            Item { Layout.fillHeight: true; Layout.fillWidth: true }

            Flow {
                Layout.fillWidth: true
                spacing: 16

                KeyHint { keys: "Space"; label: qsTr("Open") }
                KeyHint { keys: "R"; label: qsTr("Scan again") }
                KeyHint { keys: "?"; label: qsTr("Help") }
                KeyHint { keys: "Q"; label: qsTr("Quit") }
            }
        }

        HelpOverlay {
            anchors.fill: parent
            visible: win.helpVisible
        }
    }
}
