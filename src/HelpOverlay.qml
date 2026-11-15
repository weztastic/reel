import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// Every shortcut, shown with ?.
Rectangle {
    id: overlay
    color: "#d90e0e10"
    signal close()

    MouseArea { anchors.fill: parent; onClicked: overlay.close() }

    Rectangle {
        anchors.centerIn: parent
        width: Math.min(parent.width - 48, grid.implicitWidth + 64)
        height: grid.implicitHeight + 64
        radius: theme.radius
        color: "#1a1a1e"

        GridLayout {
            id: grid
            anchors.centerIn: parent
            columns: 2
            columnSpacing: 28
            rowSpacing: 10

            Repeater {
                model: [
                    ["Space", qsTr("Pause or resume")],
                    ["N", qsTr("Play another random video")],
                    ["← →", qsTr("Back or forward 10 seconds")],
                    ["M", qsTr("Mute")],
                    ["F", qsTr("Fullscreen")],
                    ["S", qsTr("Settings")],
                    ["Esc", qsTr("Close or leave fullscreen")],
                    ["?", qsTr("Shortcuts")],
                    ["Q", qsTr("Quit")]
                ]
                delegate: RowLayout {
                    required property var modelData
                    Layout.columnSpan: 2
                    spacing: 28
                    Rectangle {
                        Layout.preferredWidth: 72
                        implicitHeight: key.implicitHeight + 8
                        radius: Math.min(4, theme.radius)
                        color: "#2a2a30"
                        Label {
                            id: key
                            anchors.centerIn: parent
                            text: modelData[0]
                            font.family: "monospace"
                            color: theme.accent
                        }
                    }
                    Label { text: modelData[1] }
                }
            }
        }
    }
}
