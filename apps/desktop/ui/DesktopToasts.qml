import QtQuick
import Toastify
import Toastify.Style

// Short messages at the bottom of the page, in the snackbar roles of the Material 3 theme.
Toastify {
    id: toasts
    required property ViewerController controller
    required property DesktopTheme theme
    property bool reducedMotion: false
    // Keeps messages above whatever floats at the bottom of the page.
    property real bottomOffset: 24
    // Saves open typing first; returns false when that is not possible.
    required property var commitEdit
    property int knownTasks: 0
    property var undoToast: null
    property double undoRevision

    function dismissUndo(): void {
        dismiss(undoToast);
        undoToast = null;
    }
    function say(message: string): void {
        info(message, {
            position: Toastify.BottomCenter,
            autoClose: theme.snackbarTimeout,
            hideProgressBar: true
        });
        Accessible.announce(message, Accessible.Polite);
    }
    // Undo takes back the last step only, so the offer ends with the next edit.
    function offerUndo(message: string): void {
        undoRevision = controller.model.revision;
        undoToast = info(message, {
            position: Toastify.BottomCenter,
            autoClose: theme.snackbarTimeout,
            hideProgressBar: true,
            action: {
                label: qsTr("Undo"),
                onClick: () => {
                    if (commitEdit() && controller.model.revision === undoRevision)
                        controller.model.undo();
                }
            }
        });
        Accessible.announce(message, Accessible.Polite);
    }
    Component.onCompleted: knownTasks = controller.model.taskCount
    Connections {
        target: toasts.controller
        function onModelChanged(): void {
            toasts.dismissUndo();
            toasts.knownTasks = toasts.controller.model.taskCount;
        }
    }
    Connections {
        target: toasts.controller.model
        function onSessionChanged(): void {
            const model = toasts.controller.model;
            const removed = toasts.knownTasks - model.taskCount;
            toasts.knownTasks = model.taskCount;
            if (toasts.undoToast && model.revision !== toasts.undoRevision)
                toasts.dismissUndo();
            // With a step left to redo, the task went away through undo.
            if (removed > 0 && model.canUndo && !model.canRedo)
                toasts.offerUndo(removed === 1 ? qsTr("Task deleted") : qsTr("%1 tasks deleted").arg(removed));
        }
    }
    style: ToastifyStyleProvider {
        readonly property color ink: toasts.theme.inverseSurfaceForeground
        backgroundColor: toasts.theme.inverseSurface
        colors: ({
                info: toasts.theme.inversePrimary,
                success: toasts.theme.inversePrimary,
                warning: toasts.theme.inversePrimary,
                error: toasts.theme.inversePrimary
            })
        textColors: ({
                color: ink
            })
        closeButtonStyle: ({
                color: ink,
                opacity: 0.8,
                hoveredOpacity: 1
            })
        actionButton: ({
                minimumHeight: 32,
                backgroundColor: "transparent",
                textColor: toasts.theme.inversePrimary
            })
        fonts: ({
                family: toasts.theme.uiFont.family,
                size: toasts.theme.uiFont.pixelSize,
                weight: toasts.theme.uiFont.weight
            })
        containerSizes: ({
                minimum: 288,
                preferred: 344,
                maximum: 568,
                minimumHeight: toasts.theme.snackbarMinimumHeight
            })
        spacing: ({
                main: 8,
                content: 12,
                text: 4,
                container: 8,
                closeButton: {
                    padding: 12,
                    size: 14,
                    touchSize: 40
                }
            })
        iconSize: 20
        cornerRadius: toasts.theme.feedbackCornerRadius
        toastOffset: toasts.bottomOffset
        animation: ({
                enterDuration: toasts.reducedMotion ? 0 : 225,
                exitDuration: toasts.reducedMotion ? 0 : 195
            })
        stackTransitionDuration: toasts.reducedMotion ? 0 : 225
    }
}
