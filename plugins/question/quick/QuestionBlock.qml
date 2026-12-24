pragma ComponentBehavior: Bound
import QtQuick
import Foluma.Editor

// Question cards inside a document of any type.
ViewBlock {
    id: block
    required property DocumentView host
    readonly property QuestionModel questions: QuestionModel {
        session: block.host.session
    }
    signal linkRequested(url target)
    documentType: ""
    type: "question"
    title: qsTr("Question")
    view: Component {
        QuestionView {
            host: block.host
            questions: block.questions
            onLinkRequested: target => block.linkRequested(target)
        }
    }
}
