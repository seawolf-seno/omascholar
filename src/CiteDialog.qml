import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Omascholar's own: cite a source in MLA style. The student fills in what the
// source shows, sees the in-text citation and the Works Cited entry as they
// type, and Insert puts the first at the caret and the second in the paper's
// Works Cited section. Sources are kept for the next paper.
Dialog {
    id: root
    objectName: "citeDialog"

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

    // The source as the form shows it; see citations.h for its fields.
    property var source: ({ type: "book" })
    property string page: ""
    readonly property string inText: citations.inTextCitation(source, page)
    readonly property string entry: citations.worksCitedEntry(source)

    signal citeRequested(var source, string page)

    function setField(name, value) {
        var next = Object.assign({}, source);
        next[name] = value;
        source = next;
    }

    function startNew() {
        source = { type: "book" };
        page = "";
    }

    function choose(saved) {
        source = Object.assign({}, saved);
        page = "";
        pageField.forceActiveFocus();
    }

    function cite() {
        if (entry.length === 0)
            return;
        citeRequested(Object.assign({}, source), page);
        close();
    }

    title: qsTr("Cite a source")
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape
    implicitWidth: Math.round(720 * textScale)
    width: Math.max(0, Math.min(implicitWidth, containerWidth - 32))
    height: Math.max(0, Math.min(Math.round(760 * textScale), containerHeight - 32))
    x: Math.round((containerWidth - width) / 2)
    y: Math.round((containerHeight - height) / 2)
    padding: 24

    onOpened: {
        page = "";
        (citations.savedSources.length > 0 ? sourceList : authorsField).forceActiveFocus();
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

    component Caption: Label {
        color: root.mutedColor
        font.family: "IBM Plex Mono"
        font.pixelSize: Math.round(11 * root.textScale)
        wrapMode: Text.Wrap
        Layout.fillWidth: true
    }

    component Field: ColumnLayout {
        id: fieldRoot
        property string label
        property string name
        property string hint
        property alias input: input
        Layout.fillWidth: true
        spacing: 4
        Caption { text: fieldRoot.label }
        TextField {
            id: input
            Layout.fillWidth: true
            objectName: fieldRoot.name + "Field"
            text: root.source[fieldRoot.name] || ""
            placeholderText: fieldRoot.hint
            color: root.strongTextColor
            placeholderTextColor: root.mutedColor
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
            Keys.onReturnPressed: root.cite()
            Keys.onEnterPressed: root.cite()
        }
    }

    header: ColumnLayout {
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true
        Label {
            Layout.fillWidth: true
            Layout.leftMargin: 24
            Layout.rightMargin: 24
            Layout.topMargin: 20
            Layout.bottomMargin: 4
            text: root.title
            color: root.strongTextColor
            font.family: "IBM Plex Mono"
            font.pixelSize: Math.round(15 * root.textScale)
            font.bold: true
        }
    }

    contentItem: ScrollView {
        id: scroll
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true
        clip: true
        contentWidth: availableWidth
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

        ColumnLayout {
            width: scroll.availableWidth
            spacing: 12

            Caption {
                text: qsTr("Your sources")
                visible: sourceList.count > 0
            }

            ListView {
                id: sourceList
                objectName: "sourceList"
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(contentHeight, Math.round(132 * root.textScale))
                visible: count > 0
                clip: true
                model: citations.savedSources
                keyNavigationEnabled: true
                currentIndex: -1
                ScrollBar.vertical: ScrollBar {}
                Keys.onReturnPressed: if (currentIndex >= 0) root.choose(model[currentIndex])
                delegate: ItemDelegate {
                    required property var modelData
                    required property int index
                    width: ListView.view.width
                    highlighted: ListView.isCurrentItem
                    contentItem: Label {
                        // Plain, so a long entry can be cut short with "…".
                        text: citations.worksCitedEntry(modelData).replace(/\*/g, "")
                        color: root.textColor
                        elide: Text.ElideRight
                        font.family: "IBM Plex Mono"
                        font.pixelSize: Math.round(12 * root.textScale)
                    }
                    onClicked: {
                        sourceList.currentIndex = index;
                        root.choose(modelData);
                    }
                }
            }

            RowLayout {
                spacing: 8
                Repeater {
                    model: [
                        { type: "book", label: qsTr("Book") },
                        { type: "website", label: qsTr("Website") },
                        { type: "article", label: qsTr("Journal article") }
                    ]
                    SquareDialogButton {
                        required property var modelData
                        objectName: modelData.type + "TypeButton"
                        text: modelData.label
                        primary: root.source.type === modelData.type
                        darkMode: root.darkMode
                        textScale: root.textScale
                        activeColor: root.activeButtonColor
                        activeLabelColor: root.activeButtonLabelColor
                        onClicked: {
                            root.setField("type", modelData.type);
                            if (modelData.type === "website" && !root.source.accessed)
                                root.setField("accessed", citations.today());
                        }
                    }
                }
                Item { Layout.fillWidth: true }
                SquareDialogButton {
                    objectName: "newSourceButton"
                    text: qsTr("New source")
                    darkMode: root.darkMode
                    textScale: root.textScale
                    onClicked: {
                        root.startNew();
                        authorsField.input.forceActiveFocus();
                    }
                }
            }

            Field {
                id: authorsField
                name: "authors"
                label: qsTr("Author(s), separated by semicolons")
                hint: "Maya Okafor; Luis Reyes"
            }

            CheckBox {
                objectName: "organizationCheck"
                text: qsTr("The author is an organization")
                checked: !!root.source.organization
                font.family: "IBM Plex Mono"
                font.pixelSize: Math.round(12 * root.textScale)
                onToggled: root.setField("organization", checked)
            }

            Field {
                name: "title"
                label: root.source.type === "book" ? qsTr("Title of the book")
                     : root.source.type === "article" ? qsTr("Title of the article")
                     : qsTr("Title of the page")
            }

            Field {
                name: "container"
                visible: root.source.type !== "book"
                label: root.source.type === "article" ? qsTr("Journal or magazine")
                                                      : qsTr("Name of the website")
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                visible: root.source.type === "article"
                Field { name: "volume"; label: qsTr("Volume") }
                Field { name: "issue"; label: qsTr("Issue") }
                Field { name: "pages"; label: qsTr("Pages"); hint: "45-67" }
            }

            Field {
                name: "publisher"
                visible: root.source.type !== "article"
                label: qsTr("Publisher")
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                Field {
                    name: "date"
                    label: qsTr("Date published")
                    hint: "2024 or 2024-03-12"
                }
                Field {
                    name: "accessed"
                    visible: root.source.type === "website"
                    label: qsTr("Date you read it")
                }
            }

            Field {
                name: "url"
                label: root.source.type === "book" ? qsTr("Web address, for an online book")
                                                   : qsTr("Web address or DOI")
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 4
                Caption { text: qsTr("Page you are citing (leave empty if it has none)") }
                TextField {
                    id: pageField
                    objectName: "pageField"
                    Layout.preferredWidth: Math.round(160 * root.textScale)
                    text: root.page
                    color: root.strongTextColor
                    font.family: "IBM Plex Mono"
                    font.pixelSize: Math.round(13 * root.textScale)
                    topPadding: 6
                    bottomPadding: 6
                    leftPadding: 8
                    rightPadding: 8
                    background: Rectangle {
                        color: root.darkMode ? "#202020" : "#ffffff"
                        border.color: pageField.activeFocus ? root.activeButtonColor
                                                            : (root.darkMode ? "#424242" : "#c8c8c8")
                    }
                    onTextEdited: root.page = text
                    Keys.onReturnPressed: root.cite()
                    Keys.onEnterPressed: root.cite()
                }
            }

        }
    }

    // The preview stays in sight below the form, however far it scrolls.
    footer: ColumnLayout {
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true
        spacing: 16

        Rectangle {
            Layout.fillWidth: true
            Layout.leftMargin: 24
            Layout.rightMargin: 24
            Layout.topMargin: 12
            implicitHeight: preview.implicitHeight + 24
            color: root.darkMode ? "#202020" : "#f1f1f1"

            ColumnLayout {
                id: preview
                x: 12
                y: 12
                width: parent.width - 24
                spacing: 6
                Caption { text: qsTr("In your paper") }
                Label {
                    objectName: "inTextPreview"
                    Layout.fillWidth: true
                    text: root.inText
                    color: root.strongTextColor
                    font.family: "IBM Plex Mono"
                    font.pixelSize: Math.round(13 * root.textScale)
                    wrapMode: Text.Wrap
                }
                Caption { text: qsTr("In Works Cited") }
                Label {
                    objectName: "entryPreview"
                    Layout.fillWidth: true
                    text: root.entry
                    textFormat: Text.MarkdownText
                    color: root.strongTextColor
                    font.family: "IBM Plex Mono"
                    font.pixelSize: Math.round(13 * root.textScale)
                    wrapMode: Text.Wrap
                }
            }
        }

        RowLayout {
            Layout.leftMargin: 24
            Layout.rightMargin: 24
            Layout.bottomMargin: 20
            spacing: 8
            Item { Layout.fillWidth: true }
            SquareDialogButton {
                text: qsTr("Cancel")
                darkMode: root.darkMode
                textScale: root.textScale
                onClicked: root.close()
            }
            SquareDialogButton {
                objectName: "insertCitationButton"
                text: qsTr("Insert citation")
                primary: true
                enabled: root.entry.length > 0
                darkMode: root.darkMode
                textScale: root.textScale
                activeColor: root.activeButtonColor
                activeLabelColor: root.activeButtonLabelColor
                onClicked: root.cite()
            }
        }
    }
}
