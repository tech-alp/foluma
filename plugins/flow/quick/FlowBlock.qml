pragma ComponentBehavior: Bound
import QtQuick
import Foluma.Editor

// The flow map inside its document.
ViewBlock {
    id: block
    required property DocumentView host
    property FlowPalette colors: FlowPalette {}
    property bool reducedMotion: false
    property string currentId
    signal linkRequested(url target)
    documentType: "foluma.flow"
    type: "flow"
    title: qsTr("Flow map")
    view: Component {
        Item {
            readonly property real firstLineCenter: 12
            readonly property Item editor: null
            height: flow.height
            FlowView {
                id: flow
                objectName: "documentFlow"
                width: parent.width
                session: block.host.session
                colors: block.colors
                reducedMotion: block.reducedMotion
                dark: block.host.dark
                syntaxPalette: block.host.syntaxPalette
                codeBackground: block.host.codeBackground
                textFont: block.host.bodyFont
                codeFamily: block.host.codeFont.family
                onLinkRequested: target => block.linkRequested(target)
                Component.onCompleted: {
                    if (block.currentId)
                        currentId = block.currentId;
                    trail = trailTo(current);
                }
                onCurrentIdChanged: block.currentId = currentId
            }
        }
    }
}
