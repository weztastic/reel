import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtMultimedia

ApplicationWindow {
    id: win
    width: 1280
    height: 760
    minimumWidth: 640
    minimumHeight: 460
    visible: true
    visibility: startFullScreen ? Window.FullScreen : Window.AutomaticVisibility
    title: backend.title ? qsTr("%1 · Reel").arg(backend.title) : "Reel"
    color: "#0e0e10"

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property bool helpVisible: false
    // Settings stay open until there's something to play.
    property bool settingsOpen: !backend.ready
    // Single-key shortcuts step aside while a text field has the keyboard.
    readonly property bool typing: activeFocusItem !== null && activeFocusItem.cursorPosition !== undefined

    function toggleFullScreen() {
        win.visibility = win.visibility === Window.FullScreen ? Window.Windowed : Window.FullScreen
    }
    function seek(ms) {
        if (player.seekable)
            player.position = Math.max(0, Math.min(player.duration, player.position + ms))
    }
    // 1:05:09 or 4:07, with the language's digits.
    function clock(ms) {
        const total = Math.max(0, Math.floor(ms / 1000))
        const h = Math.floor(total / 3600), m = Math.floor(total / 60) % 60, sec = total % 60
        const locale = translator.language, l = Qt.locale()
        const num = n => n.toLocaleString(l, 'f', 0)
        const pad = n => (n < 10 ? num(0) : "") + num(n)
        return h > 0 ? num(h) + ":" + pad(m) + ":" + pad(sec) : num(m) + ":" + pad(sec)
    }
    function closeOverlays() {
        if (win.helpVisible)
            win.helpVisible = false
        else if (win.settingsOpen && backend.ready)
            win.settingsOpen = false
        else if (win.visibility === Window.FullScreen)
            win.visibility = Window.Windowed
    }

    Shortcut { sequence: "?"; context: Qt.ApplicationShortcut; enabled: !win.typing; onActivated: win.helpVisible = !win.helpVisible }
    Shortcut { sequence: "Q"; context: Qt.ApplicationShortcut; enabled: !win.typing; onActivated: Qt.quit() }
    Shortcut { sequence: "Space"; context: Qt.ApplicationShortcut; enabled: !win.typing
        onActivated: player.playbackState === MediaPlayer.PlayingState ? player.pause() : player.play() }
    Shortcut { sequence: "N"; context: Qt.ApplicationShortcut; enabled: !win.typing; onActivated: backend.next() }
    Shortcut { sequence: "Right"; context: Qt.ApplicationShortcut; enabled: !win.typing; onActivated: win.seek(10000) }
    Shortcut { sequence: "Left"; context: Qt.ApplicationShortcut; enabled: !win.typing; onActivated: win.seek(-10000) }
    Shortcut { sequence: "M"; context: Qt.ApplicationShortcut; enabled: !win.typing; onActivated: audio.muted = !audio.muted }
    Shortcut { sequence: "F"; context: Qt.ApplicationShortcut; enabled: !win.typing; onActivated: win.toggleFullScreen() }
    Shortcut { sequence: "S"; context: Qt.ApplicationShortcut; enabled: !win.typing; onActivated: win.settingsOpen = !win.settingsOpen || !backend.ready }
    Shortcut { sequence: "Esc"; context: Qt.ApplicationShortcut; onActivated: win.closeOverlays() }

    // Signing out or unticking every library brings settings back.
    Connections {
        target: backend
        function onConfigChanged() { if (!backend.ready) win.settingsOpen = true }
    }

    MediaPlayer {
        id: player
        source: backend.state === "playing" ? backend.source : ""
        videoOutput: video
        audioOutput: AudioOutput { id: audio }

        // True once frames are actually moving. Network streams often never
        // report BufferedMedia, so the position is what says it's playing.
        property bool started: false
        readonly property bool waiting: !started || mediaStatus === MediaPlayer.StalledMedia

        onSourceChanged: {
            started = false
            if (source.toString() !== "")
                play()
        }
        onPositionChanged: {
            if (!started && player.position > 0) {
                started = true
                backend.playbackStarted()
            }
        }
        onMediaStatusChanged: {
            if (player.mediaStatus === MediaPlayer.EndOfMedia)
                backend.next()
        }
        onErrorOccurred: (error, errorString) => backend.playbackFailed(errorString)
    }

    // Right-to-left languages mirror the window; the Translator sets the
    // application's layout direction.
    Item {
        id: content
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        VideoOutput {
            id: video
            anchors.fill: parent
        }

        // The title shows when a video starts or the pointer moves, then
        // gets out of the way.
        HoverHandler { id: hover }
        property bool chrome: true
        Timer { id: chromeTimer; interval: 4000; running: true; onTriggered: content.chrome = false }
        Connections {
            target: hover
            function onPointChanged() { content.chrome = true; chromeTimer.restart() }
        }
        Connections {
            target: backend
            function onNowPlayingChanged() { content.chrome = true; chromeTimer.restart() }
        }

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: nowPlaying.implicitHeight + 64
            visible: backend.state === "playing" && !win.settingsOpen
            opacity: content.chrome || player.playbackState !== MediaPlayer.PlayingState ? 1 : 0
            // Hidden controls don't catch clicks.
            enabled: opacity > 0
            Behavior on opacity { NumberAnimation { duration: 250 } }
            gradient: Gradient {
                GradientStop { position: 0; color: "transparent" }
                GradientStop { position: 1; color: "#cc000000" }
            }

            ColumnLayout {
                id: nowPlaying
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: 28
                spacing: 4

                Label {
                    Layout.fillWidth: true
                    text: backend.title
                    font.pixelSize: 26
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }
                Label {
                    Layout.fillWidth: true
                    text: backend.subtitle
                    visible: text !== ""
                    opacity: 0.75
                    font.pixelSize: 16
                    elide: Text.ElideRight
                }
                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: 4
                    spacing: 12

                    // Drag or click to seek; it follows playback otherwise.
                    Slider {
                        id: seekBar
                        objectName: "seekBar"
                        Layout.fillWidth: true
                        from: 0
                        to: Math.max(1, player.duration)
                        enabled: player.seekable
                        focusPolicy: Qt.NoFocus
                        Binding on value {
                            when: !seekBar.pressed
                            value: player.position
                            restoreMode: Binding.RestoreNone
                        }
                        onMoved: player.position = value
                        // Keep the controls up while the pointer is on them.
                        onPressedChanged: { content.chrome = true; chromeTimer.restart() }
                    }
                    Label {
                        text: win.clock(seekBar.pressed ? seekBar.value : player.position) + " / " + win.clock(player.duration)
                        opacity: 0.75
                        font.pixelSize: 13
                        font.features: { "tnum": 1 }
                    }
                }
                Label {
                    text: player.playbackState === MediaPlayer.PausedState
                          ? qsTr("Paused · Space to resume · ? for shortcuts")
                          : qsTr("N for another · ? for shortcuts")
                    opacity: 0.6
                    font.pixelSize: 13
                }
            }
        }

        // Loading and errors sit in the middle of whatever is showing.
        ColumnLayout {
            objectName: "status"
            anchors.centerIn: parent
            width: Math.min(parent.width - 64, 560)
            spacing: 16
            visible: !win.settingsOpen && (backend.state === "loading" || backend.state === "error"
                     || (backend.state === "playing" && player.waiting
                         && player.playbackState !== MediaPlayer.PausedState))

            BusyIndicator {
                Layout.alignment: Qt.AlignHCenter
                running: backend.state !== "error"
                visible: running
            }
            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: backend.state === "error" ? backend.message : qsTr("Picking something to watch…")
                font.pixelSize: 17
            }
            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                visible: backend.state === "error"
                spacing: 12
                AccentButton { text: qsTr("Try again"); onClicked: backend.next() }
                Button { text: qsTr("Settings"); flat: true; onClicked: win.settingsOpen = true }
            }
        }

        SettingsPanel {
            anchors.fill: parent
            visible: win.settingsOpen
            onDone: {
                win.settingsOpen = false
                if (backend.state !== "playing")
                    backend.next()
            }
        }

        HelpOverlay {
            anchors.fill: parent
            visible: win.helpVisible
            onClose: win.helpVisible = false
        }
    }
}
