pragma ComponentBehavior: Bound
import QtQuick
import Foluma.Editor

ViewBlock {
    documentType: ""
    type: "foluma-link-preview"
    supportsNativeBlocks: true
    title: qsTr("Link preview")
    view: Component {
        BlockExtensionView {
            id: body
            height: card.implicitHeight
            firstLineCenter: Math.min(height / 2, 20)
            LinkPreviewCard {
                id: card
                anchors.fill: parent
                url: body.session?.blockNative ? body.properties.url ?? "" : body.text.trim()
                theme: body.theme
                showOpen: true
                onOpenRequested: target => body.block?.view.linkRequested(target)
            }
        }
    }
}
