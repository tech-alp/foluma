import QtQuick

// One view a plugin offers inside a plan document. The host lists it in PlanDocumentView.views;
// the document then draws it for every {{type}} block. State here outlives the view's delegates.
QtObject {
    // The document that shows the view; it carries the plan model, colours and fonts.
    required property PlanDocumentView host
    // Must be a type the plan format knows (PlanPlugin::viewBlocks).
    required property string type
    // Shown in the host's insert menu.
    required property string title
    // The root item sets its own height and has `firstLineCenter` and `editor`, as every block body does.
    required property Component view
}
