pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Foluma.Editor

Rectangle {
    id: card
    required property StoryboardTimeline timeline
    required property var record
    required property bool catalog
    required property int placementIndex
    property bool selected: false
    radius: card.timeline.theme.radiusSmall
    color: selected ? card.timeline.theme.selectionContainer : card.timeline.theme.surfaceRaised
    border.color: selected || activeFocus ? card.timeline.theme.actionPrimary : card.timeline.theme.outlineSubtle
    border.width: selected ? 1.5 : 1
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: record.title
    Accessible.description: catalog ? qsTr("Scene source") : qsTr("Timeline clip, %1 frames").arg(record.frames)
    Accessible.onPressAction: catalog ? card.timeline.select(record.id) : card.timeline.choose(placementIndex, Qt.NoModifier)
    Keys.onReturnPressed: card.catalog ? card.timeline.select(card.record.id) : card.timeline.choose(card.placementIndex, Qt.NoModifier)
    Keys.onSpacePressed: card.catalog ? card.timeline.select(card.record.id) : card.timeline.choose(card.placementIndex, Qt.NoModifier)

    RowLayout {
        anchors.fill: parent
        anchors.margins: 7
        anchors.rightMargin: card.catalog && card.timeline.canEdit ? 29 : 7
        spacing: 6
        Item {
            Layout.preferredWidth: card.catalog ? 56 : 64
            Layout.fillHeight: true
            Rectangle {
                anchors.centerIn: parent
                width: parent.width
                height: width * 9 / 16
                radius: card.timeline.theme.radiusExtraSmall
                color: card.timeline.theme.surfaceContainer
                visible: thumbnail.status !== Image.Ready
                Text {
                    anchors.centerIn: parent
                    text: qsTr("QML")
                    font.family: card.timeline.theme.codeFamily
                    font.pixelSize: 10
                    color: card.timeline.theme.contentSecondary
                }
            }
            Image {
                id: thumbnail
                anchors.fill: parent
                source: card.record.poster ?? ""
                sourceSize.width: 160
                sourceSize.height: 90
                fillMode: Image.PreserveAspectFit
                asynchronous: true
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 3
            Text {
                Layout.fillWidth: true
                text: card.record.title
                textFormat: Text.PlainText
                color: card.selected ? card.timeline.theme.selectionContent : card.timeline.theme.contentPrimary
                font.family: card.timeline.theme.fontFamily
                font.pixelSize: 12
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
            Text {
                Layout.fillWidth: true
                visible: card.catalog || card.record.isTransition
                text: card.catalog ? (card.record.linked ? qsTr("Linked") : qsTr("Unused")) : card.record.detail
                textFormat: Text.PlainText
                color: card.selected ? card.timeline.theme.selectionContent : card.timeline.theme.contentSecondary
                font.family: card.timeline.theme.fontFamily
                font.pixelSize: 10
                elide: Text.ElideRight
            }
            Text {
                Layout.fillWidth: true
                text: card.catalog ? qsTr("%1 fr").arg(card.record.frames) : qsTr("%1–%2").arg(card.record.start).arg(card.record.start + card.record.frames - 1)
                color: card.selected ? card.timeline.theme.selectionContent : card.timeline.theme.contentSecondary
                font.family: card.timeline.theme.codeFamily
                font.pixelSize: 10
                elide: Text.ElideRight
            }
        }
    }
    MouseArea {
        id: handle
        anchors.fill: parent
        hoverEnabled: true
        preventStealing: card.timeline.canEdit
        cursorShape: card.timeline.canEdit ? pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor : Qt.PointingHandCursor
        property point origin
        property int pressedModifiers: Qt.NoModifier
        onPressed: mouse => {
            origin = Qt.point(mouse.x, mouse.y);
            pressedModifiers = mouse.modifiers;
            card.forceActiveFocus();
            if (!card.catalog && (!card.selected || pressedModifiers & (Qt.ShiftModifier | Qt.ControlModifier | Qt.MetaModifier)))
                card.timeline.choose(card.placementIndex, pressedModifiers);
        }
        onPositionChanged: mouse => {
            if (!pressed || !card.timeline.canEdit)
                return;
            const point = mapToItem(card.timeline, mouse.x, mouse.y);
            if (!card.timeline.dragging && Math.hypot(mouse.x - origin.x, mouse.y - origin.y) >= 6)
                card.timeline.startDrag(card.record, card.catalog, card.placementIndex, point);
            else if (card.timeline.dragging)
                card.timeline.moveDrag(point);
        }
        onReleased: mouse => {
            if (card.timeline.dragging)
                card.timeline.finishDrag(mapToItem(card.timeline, mouse.x, mouse.y));
            else if (card.catalog)
                card.timeline.select(card.record.id);
            else if (!(pressedModifiers & (Qt.ShiftModifier | Qt.ControlModifier | Qt.MetaModifier)))
                card.timeline.choose(card.placementIndex, Qt.NoModifier);
        }
        onCanceled: card.timeline.clearDrag()
    }
    ViewIconButton {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 2
        theme: card.timeline.theme
        symbol: "plus"
        size: 24
        iconSize: 14
        objectName: "storyAppend-" + card.record.id
        visible: card.catalog && card.timeline.canEdit
        hint: qsTr("Append scene %1").arg(card.record.title)
        onClicked: card.timeline.storyboard.insertScene(card.record.id, card.timeline.placements.length, card.timeline.storyboard.generation)
    }
}
