import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Omascholar's own: print the paper in MLA format. The student checks the
// heading (name, teacher, course, date) and title, then picks a printer or
// "Print to file" for a PDF. The name, teacher and course are remembered.
Dialog {
    id: root
    objectName: "mlaPrintDialog"

    property bool darkMode: true
    property color pageColor: darkMode ? "#101010" : "#f4f4f4"
    property color strongTextColor: darkMode ? "#eeeeee" : "#222324"
    property color mutedColor: darkMode ? "#909191" : "#7c8086"
    property color activeButtonColor: "#428bca"
    property color activeButtonLabelColor: "#ffffff"
    property real textScale: 1
    property int containerWidth: 1280
    property int containerHeight: 820
    property var heading: ({})

    signal printRequested(var heading)

    function setField(name, value) {
        var next = Object.assign({}, heading);
        next[name] = value;
        heading = next;
    }

    function printPaper() {
        printRequested(Object.assign({}, heading));
        close();
    }

    title: qsTr("Print in MLA format")
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape
    implicitWidth: Math.round(560 * textScale)
    width: Math.max(0, Math.min(implicitWidth, containerWidth - 32))
    x: Math.round((containerWidth - width) / 2)
    y: Math.round((containerHeight - height) / 2)
    padding: 24

    onOpened: (heading.name ? titleField : nameField).input.forceActiveFocus()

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
            text: root.heading[fieldRoot.name] || ""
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
            onTextEdited: root.setField(fieldRoot.name, text)
            Keys.onReturnPressed: root.printPaper()
            Keys.onEnterPressed: root.printPaper()
        }
    }

    header: Label {
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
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
        Field { id: nameField; name: "name"; label: qsTr("Your name") }
        Field { name: "teacher"; label: qsTr("Teacher") }
        Field { name: "course"; label: qsTr("Course") }
        Field { name: "date"; label: qsTr("Date") }
        Field { id: titleField; name: "title"; label: qsTr("Title") }
        Label {
            Layout.fillWidth: true
            text: qsTr("To save a PDF, choose Print to file.")
            color: root.mutedColor
            font.family: "IBM Plex Mono"
            font.pixelSize: Math.round(11 * root.textScale)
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
            text: qsTr("Cancel")
            darkMode: root.darkMode
            textScale: root.textScale
            onClicked: root.close()
        }
        SquareDialogButton {
            objectName: "printMlaButton"
            Layout.rightMargin: 24
            Layout.bottomMargin: 20
            text: qsTr("Print")
            primary: true
            darkMode: root.darkMode
            textScale: root.textScale
            activeColor: root.activeButtonColor
            activeLabelColor: root.activeButtonLabelColor
            onClicked: root.printPaper()
        }
    }
}
