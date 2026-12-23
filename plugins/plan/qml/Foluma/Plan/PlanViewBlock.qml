import QtQuick
import Foluma.Editor

// A view of the plan inside its document.
ViewBlock {
    // The document that shows the view; it carries the plan model, colours and fonts.
    required property PlanDocumentView host
    documentType: "foluma.plan"
}
