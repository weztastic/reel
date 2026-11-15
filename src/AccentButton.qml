import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

// The one main action on a screen, filled with the Omarchy accent. Material's
// button draws its own fill and ignores the accent, so this one paints it.
Button {
    id: control
    Material.roundedScale: theme.radius
    leftPadding: 22
    rightPadding: 22

    contentItem: Label {
        text: control.text
        font: control.font
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        color: control.enabled ? theme.accentForeground : "#80ffffff"
    }
    background: Rectangle {
        implicitWidth: 64
        implicitHeight: 40
        radius: theme.radius
        color: !control.enabled ? "#2a2a30"
             : control.down ? Qt.darker(theme.accent, 1.15)
             : control.hovered || control.visualFocus ? Qt.lighter(theme.accent, 1.08)
             : theme.accent
    }
}
