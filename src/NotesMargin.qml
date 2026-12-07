import QtQuick
import QtQuick.Controls

// Omascholar: the teacher's notes, while the paper is shared. The noted words
// are highlighted in the paper, and each note sits in the margin to their
// right, level with them, pushed down when notes would overlap. Clicking a
// note selects its words.
//
// Lives in the editor's Flickable, declared before the editor so the
// highlights are drawn under the text, and scrolls with it.
Item {
    id: margin

    // The TextEdit whose words are noted.
    property Item editor
    // LiveShare.notes: id, start, end, quote, note, t, changed.
    property var notes: []
    property real cardX: 0
    property real cardWidth: 240
    property real textScale: 1
    property string fontFamily
    property color pageColor
    property color panelColor
    property color textColor
    property color mutedColor
    property color noteColor: "#c8961a"
    property string hoveredId: ""

    function scaled(pixels) {
        return Math.max(1, Math.round(pixels * textScale));
    }

    // Each note's words as up to three boxes (first line, whole lines between,
    // last line) in the editor's coordinates. The extra arguments are what
    // moves the words, so the binding re-runs when they change.
    function boxesFor(start, end, width, contentHeight, fontSize) {
        if (!editor || end <= start)
            return [];
        var first = editor.positionToRectangle(start);
        var last = editor.positionToRectangle(end);
        if (last.y <= first.y)
            return [Qt.rect(first.x, first.y, Math.max(2, last.x - first.x), first.height)];
        var boxes = [Qt.rect(first.x, first.y, Math.max(2, width - first.x), first.height)];
        if (last.y > first.y + first.height)
            boxes.push(Qt.rect(0, first.y + first.height, width, last.y - first.y - first.height));
        if (last.x > 0)
            boxes.push(Qt.rect(0, last.y, last.x, last.height));
        return boxes;
    }

    // Where each card wants to be: level with the first line of its words.
    readonly property var anchorTops: {
        var out = [];
        if (!editor)
            return out;
        var unused = [editor.width, editor.contentHeight, editor.font.pixelSize];
        for (var i = 0; i < notes.length; ++i)
            out.push(editor.y + editor.positionToRectangle(notes[i].start).y);
        return out;
    }
    // Card heights as laid out, by index.
    property var heights: []
    readonly property var tops: {
        var out = [];
        var bottom = -Infinity;
        for (var i = 0; i < anchorTops.length; ++i) {
            var top = Math.max(anchorTops[i], bottom);
            out.push(top);
            bottom = top + (heights[i] || 0) + scaled(8);
        }
        return out;
    }

    function setHeight(index, height) {
        if (heights[index] === height)
            return;
        var copy = heights.slice(0, notes.length);
        copy[index] = height;
        heights = copy;
    }

    // Below the last card, so the Flickable can scroll to it.
    readonly property real notesBottom: {
        var last = tops.length - 1;
        return last < 0 ? 0 : tops[last] + (heights[last] || 0);
    }

    Repeater {
        model: margin.notes
        delegate: Repeater {
            id: noteBoxes
            readonly property var note: modelData
            model: margin.boxesFor(note.start, note.end, margin.editor ? margin.editor.width : 0,
                                   margin.editor ? margin.editor.contentHeight : 0,
                                   margin.editor ? margin.editor.font.pixelSize : 0)
            delegate: Rectangle {
                objectName: "noteHighlight"
                x: margin.editor.x + modelData.x
                y: margin.editor.y + modelData.y
                width: modelData.width
                height: modelData.height
                radius: 2
                color: margin.noteColor
                opacity: margin.hoveredId === noteBoxes.note.id ? 0.42 : 0.22
                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: Math.max(1, margin.scaled(2))
                    color: margin.noteColor
                    opacity: 0.9
                }
            }
        }
    }

    Repeater {
        model: margin.notes
        delegate: Rectangle {
            id: card
            objectName: "teacherNote"
            required property var modelData
            required property int index
            readonly property string noteText: modelData.note
            x: margin.cardX
            y: margin.tops[index] !== undefined ? margin.tops[index] : 0
            width: margin.cardWidth
            height: body.implicitHeight + margin.scaled(20)
            radius: margin.scaled(6)
            color: margin.panelColor
            border.color: hit.containsMouse ? margin.noteColor : Qt.rgba(margin.mutedColor.r, margin.mutedColor.g, margin.mutedColor.b, 0.35)
            border.width: 1
            onHeightChanged: margin.setHeight(index, height)
            Component.onCompleted: margin.setHeight(index, height)

            Rectangle {
                width: margin.scaled(3)
                height: parent.height
                radius: parent.radius
                color: margin.noteColor
            }

            Column {
                id: body
                x: margin.scaled(14)
                y: margin.scaled(10)
                width: parent.width - margin.scaled(24)
                spacing: margin.scaled(4)

                Label {
                    width: parent.width
                    text: qsTr("Your teacher") + " · "
                        + new Date(card.modelData.t * 1000).toLocaleTimeString(Qt.locale(), Locale.ShortFormat)
                    color: margin.mutedColor
                    font.family: margin.fontFamily
                    font.pixelSize: margin.scaled(11)
                    elide: Text.ElideRight
                }
                Label {
                    width: parent.width
                    // Document and teacher text: never read as HTML.
                    textFormat: Text.PlainText
                    text: "“" + card.modelData.quote + "”"
                    color: margin.mutedColor
                    font.family: margin.fontFamily
                    font.pixelSize: margin.scaled(12)
                    font.italic: true
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }
                Label {
                    objectName: "teacherNoteText"
                    width: parent.width
                    textFormat: Text.PlainText
                    text: card.modelData.note
                    color: margin.textColor
                    font.family: margin.fontFamily
                    font.pixelSize: margin.scaled(14)
                    wrapMode: Text.Wrap
                }
                Label {
                    visible: card.modelData.changed
                    width: parent.width
                    text: qsTr("You've since rewritten these words.")
                    color: margin.mutedColor
                    font.family: margin.fontFamily
                    font.pixelSize: margin.scaled(11)
                    wrapMode: Text.Wrap
                }
            }

            MouseArea {
                id: hit
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onContainsMouseChanged: margin.hoveredId = containsMouse ? card.modelData.id
                    : (margin.hoveredId === card.modelData.id ? "" : margin.hoveredId)
                onClicked: {
                    margin.editor.forceActiveFocus();
                    margin.editor.select(card.modelData.start, card.modelData.end);
                }
            }
        }
    }
}
