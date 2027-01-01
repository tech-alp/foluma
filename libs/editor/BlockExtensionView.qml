pragma ComponentBehavior: Bound
import QtQuick

// A registered fenced block body. The same document session supplies its text and history.
Item {
    id: body

    property DocumentBlock block: null
    // A host can own a persistent workspace instead of tying it to a recycled ListView delegate.
    // Both paths edit the same session-scoped block ID, revision and undo history.
    property DocumentSession hostSession: null
    property ViewTheme hostTheme: null
    property string hostBlockId: ""
    readonly property DocumentSession session: block?.view.session ?? hostSession
    readonly property ViewTheme theme: block?.view.viewTheme ?? hostTheme ?? fallbackTheme
    readonly property string blockId: block?.blockId ?? hostBlockId
    readonly property var directBlock: {
        if (!hostSession || !hostBlockId)
            return ({});
        hostSession.revision;
        return hostSession.blocks.block(hostBlockId);
    }
    readonly property string text: block?.extensionText ?? directBlock.extensionText ?? ""
    readonly property var properties: block?.blockProperties ?? directBlock.blockProperties ?? ({})
    readonly property Item editor: null
    property real firstLineCenter: Math.min(height / 2, 16)

    function replaceText(value: string, expectedRevision: var): bool {
        return !!body.blockId && !!body.session && body.session.blocks.setExtensionText(body.blockId, value, expectedRevision);
    }

    function replaceProperty(key: string, value: var, expectedRevision: var): bool {
        return !!body.blockId && !!body.session && body.session.blocks.setBlockProperty(body.blockId, key, value, expectedRevision);
    }

    ViewTheme {
        id: fallbackTheme
    }
}
