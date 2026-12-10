import QtQuick
import QtQuick.Layouts

Rectangle {
    color: "#0e0e10"

    component HelpLine: RowLayout {
        required property string keys
        required property string label
        Layout.fillWidth: true
        spacing: 16

        Text {
            text: keys
            color: theme.accent
            font.pixelSize: 14
            font.bold: true
            Layout.preferredWidth: 88
        }

        Text {
            text: label
            color: "#f4f4f5"
            font.pixelSize: 15
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 28
        spacing: 16

        Text {
            text: qsTr("Shortcuts")
            color: "#f7f7f8"
            font.pixelSize: 26
            font.bold: true
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 12

            HelpLine { keys: "?"; label: qsTr("Show or hide this help") }
            HelpLine { keys: "Q"; label: qsTr("Quit") }
            HelpLine { keys: "Space"; label: qsTr("Open the selected phone") }
            HelpLine { keys: "Enter"; label: qsTr("Open the selected phone") }
            HelpLine { keys: "R"; label: qsTr("Scan again") }
            HelpLine { keys: "Up / K"; label: qsTr("Select the previous phone") }
            HelpLine { keys: "Down / J"; label: qsTr("Select the next phone") }
            HelpLine { keys: "1–9"; label: qsTr("Open a numbered phone") }
        }

        Item { Layout.fillHeight: true }
    }
}
