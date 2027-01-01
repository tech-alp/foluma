import QtQuick

// One view a plugin offers inside a document. The host lists it, and the document draws it for every
// {{type}} block. State here outlives the view's delegates.
QtObject {
    // Empty documentType allows any document. Type matches a registered section, document view or fence.
    required property string documentType
    required property string type
    // Native JSON properties are a different contract from Markdown fence text. Opt in explicitly.
    property bool supportsNativeBlocks: false
    // Shown in the host's insert menu.
    required property string title
    // Use BlockExtensionView for a fenced block body, or supply firstLineCenter and editor directly.
    required property Component view
}
