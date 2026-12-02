import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "." as UI

Dialog {
    id: panel
    objectName: "djiSloRecoveryDialog"
    required property var tool
    required property var controller
    property var videos: []
    property url sourceFolder: ""
    property url outputFolder: ""
    property url audioFile: ""
    readonly property bool editorBusy: controller.loading || controller.exporting || controller.generatingSubtitles
    function pathText(url) { return decodeURIComponent(String(url).replace(/^file:\/\//, "")) }
    function fileName(url) { return pathText(url).split("/").pop() }
    onVideosChanged: {
        audioFile = ""
        if (videos.length) sourceFolder = ""
    }
    onSourceFolderChanged: {
        audioFile = ""
        if (String(sourceFolder)) { videos = []; matching.checked = true }
    }
    onAudioFileChanged: if (String(audioFile)) matching.checked = false
    title: "Recover DJI SLO"
    anchors.centerIn: parent
    width: Math.min(parent.width - 40, 560)
    height: Math.min(parent.height - 40, implicitHeight, 680)
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape
    onOpened: chooseVideos.forceActiveFocus()
    onClosed: tool.cancel()

    contentItem: ScrollView {
        id: scroll
        implicitHeight: fields.implicitHeight
        contentWidth: availableWidth
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ColumnLayout {
            id: fields
            width: scroll.availableWidth
            spacing: UI.Theme.gutter
            Label {
                text: "Restore normal playback speed without re-encoding video. Originals are kept."
                Layout.fillWidth: true
                wrapMode: Text.Wrap
            }
            Flow {
                Layout.fillWidth: true
                spacing: UI.Theme.gutter
                UI.Button {
                    id: chooseVideos
                    objectName: "chooseDjiVideosButton"
                    text: "Choose videos…"
                    enabled: !panel.tool.running
                    onClicked: {
                        var selected = panel.tool.chooseVideos()
                        if (selected.length) panel.videos = selected
                    }
                }
                UI.Button {
                    objectName: "chooseDjiFolderButton"
                    text: "Choose folder…"
                    helpText: "Recover videos in a folder and its subfolders"
                    enabled: !panel.tool.running
                    onClicked: { var folder = panel.tool.chooseSourceFolder(); if (String(folder)) panel.sourceFolder = folder }
                }
            }
            Label {
                text: String(panel.sourceFolder) ? panel.pathText(panel.sourceFolder) + "\nIncludes subfolders" : panel.videos.length ? Array.from(panel.videos).slice(0,3).map(panel.fileName).join("\n") + (panel.videos.length > 3 ? "\n+ " + (panel.videos.length - 3) + " more videos" : "") : "No videos or folder selected"
                Layout.fillWidth: true
                wrapMode: Text.WrapAnywhere
                textFormat: Text.PlainText
                Accessible.name: "Selected DJI videos or folder"
            }
            RowLayout {
                Layout.fillWidth: true
                Label { text: "Speed correction" }
                UI.ComboBox {
                    id: speed
                    objectName: "djiSloSpeedChoice"
                    model: ["Auto", "4×", "8×"]
                    Layout.fillWidth: true
                    enabled: !panel.tool.running
                    Accessible.name: "DJI SLO speed correction"
                }
            }
            Label {
                text: "Auto uses companion audio timing to choose 4× or 8×. Uncertain files are marked Needs review."
                Layout.fillWidth: true
                wrapMode: Text.Wrap
            }
            Label { text: "Output folder" }
            RowLayout {
                Layout.fillWidth: true
                UI.TextField {
                    objectName: "djiSloOutputFolder"
                    text: panel.pathText(panel.outputFolder)
                    placeholderText: "Choose a separate folder"
                    readOnly: true
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    Accessible.name: "Recovery output folder"
                }
                UI.Button {
                    text: "Choose…"
                    Accessible.name: "Choose recovery output folder"
                    enabled: !panel.tool.running
                    onClicked: { var folder = panel.tool.chooseFolder(); if (String(folder)) panel.outputFolder = folder }
                }
            }
            CheckBox {
                id: matching
                objectName: "matchDjiAudioCheck"
                text: "Match audio by filename"
                checked: true
                enabled: !panel.tool.running
                Layout.fillWidth: true
                Accessible.description: "Find a unique same-named AAC, WAV, M4A or MP3 in each video's folder"
                onCheckedChanged: if (checked) panel.audioFile = ""
            }
            Flow {
                visible: panel.videos.length === 1 && !String(panel.sourceFolder)
                Layout.fillWidth: true
                spacing: UI.Theme.gutter
                UI.Button {
                    objectName: "chooseDjiAudioButton"
                    text: "Choose other audio…"
                    enabled: !panel.tool.running && panel.videos.length === 1
                    onClicked: { var audio = panel.tool.chooseAudio(); if (String(audio)) panel.audioFile = audio }
                }
                UI.Button {
                    text: "Clear audio"
                    visible: String(panel.audioFile).length > 0
                    enabled: !panel.tool.running
                    onClicked: panel.audioFile = ""
                }
            }
            Label {
                text: String(panel.audioFile) ? panel.fileName(panel.audioFile) : matching.checked ? "Uses one same-named AAC, WAV, M4A or MP3 per video. Multiple matches need review." : "Video only. Choose 4× or 8×, or select companion audio for Auto."
                Layout.fillWidth: true
                wrapMode: Text.WrapAnywhere
                textFormat: Text.PlainText
            }
            Label {
                objectName: "djiSloStatus"
                text: panel.tool.status || "Copies keep their filenames. Existing files are never replaced."
                Layout.fillWidth: true
                wrapMode: Text.WrapAnywhere
                textFormat: Text.PlainText
                Accessible.role: Accessible.StaticText
            }
            ProgressBar {
                visible: panel.tool.running
                Layout.fillWidth: true
                value: panel.tool.progress
                indeterminate: panel.tool.progress < 0
                Accessible.name: "DJI recovery progress"
            }
            TextArea {
                objectName: "djiSloResults"
                visible: panel.tool.results.length > 0
                text: panel.tool.results.join("\n")
                textFormat: TextEdit.PlainText
                readOnly: true
                selectByMouse: true
                wrapMode: TextEdit.WrapAnywhere
                Layout.fillWidth: true
                Accessible.name: "Recovery results"
            }
            Flow {
                Layout.fillWidth: true
                spacing: UI.Theme.gutter
                UI.Button {
                    objectName: "recoverDjiSloButton"
                    text: String(panel.sourceFolder) ? "Recover folder" : "Recover"
                    highlighted: true
                    enabled: !panel.tool.running && !panel.editorBusy && (panel.videos.length > 0 || String(panel.sourceFolder).length > 0) && String(panel.outputFolder).length > 0 && (speed.currentIndex !== 0 || matching.checked || String(panel.audioFile).length > 0)
                    onClicked: {
                        var factor = [0,4,8][speed.currentIndex]
                        if (String(panel.sourceFolder)) panel.tool.startFolder(panel.sourceFolder, panel.outputFolder, factor, matching.checked)
                        else panel.tool.start(panel.videos, panel.outputFolder, factor, panel.audioFile, matching.checked)
                    }
                }
                UI.Button {
                    objectName: "cancelDjiSloButton"
                    text: "Cancel"
                    visible: panel.tool.running
                    onClicked: panel.tool.cancel()
                }
                UI.Button {
                    objectName: "importDjiRecoveredButton"
                    text: "Import recovered files"
                    visible: panel.tool.recoveredUrls.length > 0
                    enabled: !panel.tool.running && !panel.editorBusy
                    onClicked: panel.controller.importMediaUrls(panel.tool.recoveredUrls)
                }
                UI.Button {
                    text: "Open output folder"
                    visible: panel.tool.recoveredUrls.length > 0
                    onClicked: Qt.openUrlExternally(panel.tool.recoveredUrls[0].toString().replace(/[^/]*$/, ""))
                }
            }
        }
    }
    footer: DialogButtonBox {
        UI.Button { text: "Close"; DialogButtonBox.buttonRole: DialogButtonBox.RejectRole }
    }
}
