import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Omascholar's own: Share with teacher. The student joins their class with
// the code the teacher gives them; from then on the teacher sees this paper
// as it is written, until the student stops. It says so plainly.
Dialog {
    id: root
    objectName: "shareDialog"

    property bool darkMode: true
    property color pageColor: darkMode ? "#101010" : "#f4f4f4"
    property color textColor: darkMode ? "#d0d0d0" : "#42464c"
    property color strongTextColor: darkMode ? "#eeeeee" : "#222324"
    property color mutedColor: darkMode ? "#909191" : "#7c8086"
    property color activeButtonColor: "#428bca"
    property color activeButtonLabelColor: "#ffffff"
    property real textScale: 1
    property int containerWidth: 1280
    property int containerHeight: 820
    property var settings: ({})

    signal startRequested(string server, string code, string name)
    signal stopRequested()

    function join() {
        startRequested(serverField.input.text, codeField.input.text, nameField.input.text);
    }

    title: qsTr("Share with teacher")
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape
    implicitWidth: Math.round(560 * textScale)
    width: Math.max(0, Math.min(implicitWidth, containerWidth - 32))
    x: Math.round((containerWidth - width) / 2)
    y: Math.round((containerHeight - height) / 2)
    padding: 24

    onOpened: {
        settings = liveShare.savedSettings();
        if (!liveShare.sharing)
            (settings.code ? nameField : codeField).input.forceActiveFocus();
    }

    Connections {
        target: liveShare
        function onStateChanged() {
            if (liveShare.state === "live" && root.opened)
                root.close();
        }
    }

    Overlay.modal: Rectangle {
        color: Qt.rgba(root.pageColor.r, root.pageColor.g, root.pageColor.b, 0.8)
    }

    background: Rectangle {
        color: root.darkMode ? "#181818" : "#fbfbfb"
        border.color: root.darkMode ? "#343434" : "#d8d8d8"
        border.width: 1
        radius: 0
    }

    component Field: ColumnLayout {
        id: fieldRoot
        property string label
        property string name
        property string hint
        property alias input: input
        Layout.fillWidth: true
        spacing: 4
        Label {
            text: fieldRoot.label
            color: root.mutedColor
            font.family: "IBM Plex Mono"
            font.pixelSize: Math.round(11 * root.textScale)
        }
        TextField {
            id: input
            Layout.fillWidth: true
            objectName: fieldRoot.name + "Field"
            text: root.settings[fieldRoot.name] || ""
            placeholderText: fieldRoot.hint
            placeholderTextColor: root.mutedColor
            color: root.strongTextColor
            font.family: "IBM Plex Mono"
            font.pixelSize: Math.round(13 * root.textScale)
            selectByMouse: true
            topPadding: 6
            bottomPadding: 6
            leftPadding: 8
            rightPadding: 8
            background: Rectangle {
                color: root.darkMode ? "#202020" : "#ffffff"
                border.color: input.activeFocus ? root.activeButtonColor
                                                : (root.darkMode ? "#424242" : "#c8c8c8")
            }
            Keys.onReturnPressed: root.join()
            Keys.onEnterPressed: root.join()
        }
    }

    header: Label {
        leftPadding: 24
        rightPadding: 24
        topPadding: 20
        bottomPadding: 4
        text: root.title
        color: root.strongTextColor
        font.family: "IBM Plex Mono"
        font.pixelSize: Math.round(15 * root.textScale)
        font.bold: true
    }

    contentItem: ColumnLayout {
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true
        spacing: 12

        Label {
            Layout.fillWidth: true
            text: liveShare.sharing
                ? qsTr("Your teacher sees this paper as you write it, and can replay how you wrote it. You can stop sharing at any time.")
                : qsTr("While you share, your teacher sees this paper as you write it, and can replay how you wrote it. Ask your teacher for the class code.")
            color: root.textColor
            font.family: "IBM Plex Mono"
            font.pixelSize: Math.round(12 * root.textScale)
            wrapMode: Text.Wrap
        }

        Field { id: serverField; name: "server"; label: qsTr("Class server"); hint: "localhost:8765"; visible: !liveShare.sharing }
        Field { id: codeField; name: "code"; label: qsTr("Class code"); visible: !liveShare.sharing }
        Field { id: nameField; name: "name"; label: qsTr("Your name"); visible: !liveShare.sharing }

        Label {
            objectName: "shareError"
            Layout.fillWidth: true
            visible: text !== ""
            text: liveShare.error
            color: "#d9534f"
            font.family: "IBM Plex Mono"
            font.pixelSize: Math.round(12 * root.textScale)
            wrapMode: Text.Wrap
        }
    }

    footer: RowLayout {
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true
        spacing: 8
        Item { Layout.fillWidth: true }
        SquareDialogButton {
            Layout.bottomMargin: 20
            text: qsTr("Close")
            darkMode: root.darkMode
            textScale: root.textScale
            onClicked: root.close()
        }
        SquareDialogButton {
            objectName: "shareButton"
            Layout.rightMargin: 24
            Layout.bottomMargin: 20
            text: liveShare.sharing ? qsTr("Stop sharing")
                : liveShare.state === "joining" ? qsTr("Joining…") : qsTr("Start sharing")
            enabled: liveShare.state !== "joining"
            primary: true
            darkMode: root.darkMode
            textScale: root.textScale
            activeColor: root.activeButtonColor
            activeLabelColor: root.activeButtonLabelColor
            onClicked: liveShare.sharing ? root.stopRequested() : root.join()
        }
    }
}
