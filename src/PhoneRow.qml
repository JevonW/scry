import QtQuick
import QtQuick.Layouts

Rectangle {
    id: row
    required property int index
    required property string name
    required property string address

    readonly property bool selected: index === backend.selected
    property bool hovered: false

    implicitHeight: 72
    radius: Math.min(4, theme.radius)
    color: "#17171b"
    border.width: selected ? 1 : 0
    border.color: theme.accent

    // The fill sits under the labels. A full accent wash would fight the text.
    Rectangle {
        anchors.fill: parent
        radius: parent.radius
        color: theme.accent
        opacity: row.selected ? 0.16 : (row.hovered ? 0.08 : 0)
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        spacing: 12

        // The digit matches the key that opens this row, so it stays Western.
        Text {
            text: row.index < 9 ? String(row.index + 1) : ""
            color: theme.accent
            font.pixelSize: 15
            font.bold: true
            Layout.preferredWidth: 18
            horizontalAlignment: Text.AlignHCenter
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2

            Text {
                text: row.name
                color: "#f4f4f5"
                font.pixelSize: 16
                elide: Text.ElideRight
                Layout.fillWidth: true
            }

            Text {
                text: row.address
                color: "#a1a1aa"
                font.pixelSize: 13
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
        }
    }

    HoverHandler {
        onHoveredChanged: row.hovered = hovered
    }

    // A drag inside the list would steal the click after a few pixels.
    MouseArea {
        anchors.fill: parent
        preventStealing: true
        onClicked: backend.openIndex(row.index)
    }
}
