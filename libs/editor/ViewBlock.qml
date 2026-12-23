import QtQuick

// One view a plugin offers inside a document. The host lists it, and the document draws it for every
// {{type}} block. State here outlives the view's delegates.
QtObject {
    // The document type that can hold the view, and the view's name there (Plugin::viewBlocks).
    required property string documentType
    required property string type
    // Shown in the host's insert menu.
    required property string title
    // The root item sets its own height and has `firstLineCenter` and `editor`, as every block body does.
    required property Component view
}
