pragma ComponentBehavior: Bound
import QtQuick

// A registered fenced block body. The same document session supplies its text and history.
Item {
    id: body

    property DocumentBlock block: null
    readonly property DocumentSession session: block?.view.session ?? null
    readonly property ViewTheme theme: block?.view.viewTheme ?? fallbackTheme
    readonly property string text: block?.extensionText ?? ""
    readonly property var properties: block?.blockProperties ?? ({})
    readonly property Item editor: null
    property real firstLineCenter: Math.min(height / 2, 16)

    function replaceText(value: string, expectedRevision: var): bool {
        return !!body.block && !!body.session && body.session.blocks.setExtensionText(body.block.blockId, value, expectedRevision);
    }

    function replaceProperty(key: string, value: var, expectedRevision: var): bool {
        return !!body.block && !!body.session && body.session.blocks.setBlockProperty(body.block.blockId, key, value, expectedRevision);
    }

    ViewTheme {
        id: fallbackTheme
    }
}
