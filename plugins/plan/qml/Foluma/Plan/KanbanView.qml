pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    required property PlanListModel sourceModel
    signal selectTask(string id)
    ColumnLayout {
        anchors.fill: parent
        spacing: 8
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 12
            Repeater {
                model: [qsTr("Açık"), qsTr("Yapılıyor"), qsTr("Tamamlandı")]
                Item {
                    id: column
                    required property int index
                    required property string modelData
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    KanbanDropTarget {
                        anchors.fill: parent
                        dragLayer: boardDrag
                        status: ["todo", "doing", "done"][column.index]
                    }
                    ColumnLayout {
                        anchors.fill: parent
                        Label {
                            text: column.modelData
                            font.bold: true
                            font.pixelSize: 18
                        }
                        KanbanTaskList {
                            id: tasks
                            dragLayer: boardDrag
                            columnStatus: ["todo", "doing", "done"][column.index]
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            spacing: 8
                            model: [root.sourceModel.todo, root.sourceModel.doing, root.sourceModel.done][column.index]
                            delegate: Item {
                                id: slot
                                required property int index
                                required property string taskId
                                required property string title
                                required property string status
                                required property string note
                                required property bool reviewed
                                readonly property real insertionGap: tasks.gapBefore(index)
                                width: tasks.width
                                height: card.implicitHeight + insertionGap
                                function focusTask(): void {
                                    dragHandle.forceActiveFocus(Qt.OtherFocusReason);
                                }
                                ListView.onPooled: dragHandle.cancelGesture()
                                ListView.onReused: dragHandle.cancelGesture()
                                Frame {
                                    id: card
                                    objectName: "kanban-card-" + slot.taskId
                                    width: slot.width
                                    y: slot.insertionGap
                                    opacity: boardDrag.dragging && boardDrag.controller.taskId === slot.taskId ? 0.35 : 1
                                    scale: boardDrag.dragging && boardDrag.controller.taskId === slot.taskId ? 0.98 : 1
                                    Behavior on scale {
                                        NumberAnimation {
                                            duration: boardDrag.motionEnabled ? 120 : 0
                                            easing.type: Easing.OutQuad
                                        }
                                    }
                                    ColumnLayout {
                                        width: parent.width
                                        RowLayout {
                                            Layout.fillWidth: true
                                            TaskButton {
                                                Layout.fillWidth: true
                                                text: slot.title
                                                onClicked: root.selectTask(slot.taskId)
                                                Accessible.name: slot.title
                                            }
                                            KanbanDragHandle {
                                                id: dragHandle
                                                objectName: "drag-handle-" + slot.taskId
                                                dragLayer: boardDrag
                                                taskId: slot.taskId
                                                title: slot.title
                                                sourceItem: card
                                                statusControl: statusCombo
                                            }
                                        }
                                        Label {
                                            Layout.fillWidth: true
                                            visible: slot.note.length > 0
                                            text: slot.note
                                            textFormat: Text.PlainText
                                            wrapMode: Text.Wrap
                                            maximumLineCount: 3
                                            elide: Text.ElideRight
                                        }
                                        ComboBox {
                                            id: statusCombo
                                            Layout.fillWidth: true
                                            model: [qsTr("Açık"), qsTr("Yapılıyor"), qsTr("Tamamlandı")]
                                            objectName: "kanban-status-" + slot.taskId
                                            currentIndex: ["todo", "doing", "done"].indexOf(slot.status)
                                            onActivated: index => boardDrag.changeStatus(slot.taskId, ["todo", "doing", "done"][index])
                                            Accessible.name: qsTr("Görev durumu") + ": " + slot.title
                                        }
                                        CheckBox {
                                            text: qsTr("İnceledim")
                                            checked: slot.reviewed
                                            onClicked: root.sourceModel.setReviewed(slot.taskId, checked, root.sourceModel.revision)
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: !root.sourceModel.editable ? qsTr("Bu belge salt okunur.") : boardDrag.dragging ? qsTr("Sütuna bırakın · Esc ile iptal") : boardDrag.message || qsTr("⋮⋮ tutamacından sürükleyin. Klavye için durum alanını kullanın.")
            textFormat: Text.PlainText
        }
    }
    KanbanDragLayer {
        id: boardDrag
        anchors.fill: parent
        sourceModel: root.sourceModel
    }
}
