import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// Sign in, pick the server and libraries, and choose whether to play at login.
Rectangle {
    id: panel
    color: "#0e0e10"
    signal done()

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    // Clicks behind the panel don't reach the video.
    MouseArea { anchors.fill: parent }

    ScrollView {
        anchors.fill: parent
        contentWidth: availableWidth

        ColumnLayout {
            width: Math.min(parent.width - 48, 560)
            x: (parent.width - width) / 2
            spacing: 14

            Item { Layout.preferredHeight: 32 }

            Label {
                text: qsTr("Reel settings")
                font.pixelSize: 28
                font.weight: Font.DemiBold
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                visible: backend.state === "setup" && backend.message !== ""
                text: backend.message
                color: theme.accent
            }

            // --- Account ---
            Label { text: qsTr("Plex account"); font.pixelSize: 18; font.weight: Font.DemiBold; Layout.topMargin: 12 }

            RowLayout {
                visible: !backend.signedIn && backend.state !== "linking"
                AccentButton {
                    text: qsTr("Sign in with Plex")
                    onClicked: backend.startLink()
                }
            }

            Rectangle {
                Layout.fillWidth: true
                visible: backend.state === "linking"
                implicitHeight: linking.implicitHeight + 32
                radius: theme.radius
                color: "#1a1a1e"

                ColumnLayout {
                    id: linking
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 10
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: qsTr("Go to plex.tv/link and enter this code:")
                    }
                    Label {
                        text: backend.linkCode
                        font.pixelSize: 44
                        font.weight: Font.Bold
                        font.letterSpacing: 8
                        color: theme.accent
                    }
                    RowLayout {
                        spacing: 12
                        AccentButton { text: qsTr("Open plex.tv/link"); onClicked: Qt.openUrlExternally("https://plex.tv/link") }
                        Button { text: qsTr("Cancel"); flat: true; onClicked: backend.cancelLink() }
                        BusyIndicator { implicitWidth: 32; implicitHeight: 32; running: true }
                    }
                }
            }

            RowLayout {
                visible: backend.signedIn
                spacing: 12
                Label { text: qsTr("Signed in"); opacity: 0.8 }
                Button { text: qsTr("Sign out"); flat: true; onClicked: backend.signOut() }
            }

            // --- Server ---
            Label {
                text: qsTr("Server")
                font.pixelSize: 18
                font.weight: Font.DemiBold
                Layout.topMargin: 12
                visible: backend.signedIn
            }
            TextField {
                id: serverField
                Layout.fillWidth: true
                visible: backend.signedIn
                placeholderText: qsTr("Server address, like 192.168.1.20:32400")
                text: backend.serverUrl
                onAccepted: backend.setServerUrl(text)
                onActiveFocusChanged: if (!activeFocus && text !== backend.serverUrl) backend.setServerUrl(text)
                Keys.onEscapePressed: { text = backend.serverUrl; panel.forceActiveFocus() }
            }
            Flow {
                Layout.fillWidth: true
                visible: backend.signedIn && backend.servers.length > 0
                spacing: 8
                Repeater {
                    model: backend.servers
                    delegate: Button {
                        required property var modelData
                        required property int index
                        text: modelData.local ? qsTr("%1 (this network)").arg(modelData.name) : modelData.name
                        readonly property bool current: modelData.uri === backend.serverUrl
                        Material.background: current ? theme.accent : "#2a2a30"
                        Material.foreground: current ? theme.accentForeground : "white"
                        onClicked: backend.chooseServer(index)
                    }
                }
            }

            // --- Libraries ---
            RowLayout {
                Layout.topMargin: 12
                visible: backend.signedIn && backend.serverUrl !== ""
                Label { text: qsTr("Libraries"); font.pixelSize: 18; font.weight: Font.DemiBold }
                BusyIndicator { implicitWidth: 28; implicitHeight: 28; running: backend.librariesLoading; visible: running }
                Item { Layout.fillWidth: true }
                Button { text: qsTr("Reload"); flat: true; onClicked: backend.refreshLibraries() }
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                opacity: 0.7
                visible: backend.signedIn && backend.serverUrl !== "" && !backend.librariesLoading && backend.libraries.length === 0
                text: qsTr("No movie or TV libraries found on this server.")
            }
            Repeater {
                model: backend.libraries
                delegate: CheckBox {
                    required property var modelData
                    text: modelData.type === "show" ? qsTr("%1 (TV episodes)").arg(modelData.title)
                                                    : qsTr("%1 (movies)").arg(modelData.title)
                    checked: modelData.selected
                    onToggled: backend.setLibrarySelected(modelData.key, checked)
                }
            }

            // --- Startup ---
            Label { text: qsTr("Startup"); font.pixelSize: 18; font.weight: Font.DemiBold; Layout.topMargin: 12 }
            Switch {
                text: qsTr("Play a random video when I log in")
                checked: backend.autostart
                onToggled: backend.setAutostart(checked)
            }

            RowLayout {
                Layout.topMargin: 20
                spacing: 12
                AccentButton {
                    text: qsTr("Play")
                    enabled: backend.ready
                    onClicked: panel.done()
                }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    opacity: 0.6
                    visible: !backend.ready
                    text: !backend.signedIn ? qsTr("Sign in to get started.")
                        : backend.serverUrl === "" ? qsTr("Pick or type your server.")
                        : qsTr("Tick at least one library.")
                }
            }

            Item { Layout.preferredHeight: 32 }
        }
    }
}
