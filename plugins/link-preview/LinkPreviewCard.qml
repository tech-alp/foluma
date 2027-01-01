pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Foluma.Editor
import Foluma.LinkPreview

Item {
    id: card

    property url url
    property ViewTheme theme: fallbackTheme
    property UrlAttributes attributes: provider
    property bool showOpen: false
    signal openRequested(url target)

    onUrlChanged: attributes?.reset()
    implicitHeight: body.implicitHeight + 24
    objectName: "linkPreviewCard"

    UrlAttributes {
        id: provider
    }
    ViewTheme {
        id: fallbackTheme
    }
    ViewCard {
        anchors.fill: parent
        theme: card.theme
    }

    component Caption: Text {
        textFormat: Text.PlainText
        font.family: card.theme.fontFamily
        font.pixelSize: 13
        color: card.theme.contentSecondary
        wrapMode: Text.WrapAnywhere
        Layout.fillWidth: true
    }

    ColumnLayout {
        id: body
        anchors {
            fill: parent
            margins: 12
        }
        spacing: 10

        Caption {
            text: qsTr("LINK PREVIEW")
            font.weight: Font.DemiBold
        }
        Caption {
            visible: card.showOpen
            text: card.url.toString()
            maximumLineCount: 2
            elide: Text.ElideRight
        }
        RowLayout {
            visible: card.attributes.status === UrlAttributes.Ready
            Layout.fillWidth: true
            spacing: 16
            Rectangle {
                visible: card.attributes.cover.toString().length > 0
                Layout.preferredWidth: Math.min(144, card.width * 0.32)
                Layout.preferredHeight: 98
                radius: card.theme.radiusSmall
                color: card.theme.surfaceRaised
                Image {
                    anchors.fill: parent
                    anchors.margins: 4
                    // Only C++ supplies a bounded, re-encoded local data PNG.
                    source: card.attributes.cover
                    sourceSize: Qt.size(384, 256)
                    fillMode: Image.PreserveAspectFit
                    cache: false
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6
                Caption {
                    objectName: "linkPreviewHostname"
                    text: card.attributes.hostname + (card.attributes.siteType ? " • " + card.attributes.siteType : "")
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }
                Caption {
                    objectName: "linkPreviewTitle"
                    text: card.attributes.title
                    color: card.theme.contentPrimary
                    font.pixelSize: 17
                    font.weight: Font.DemiBold
                    maximumLineCount: 3
                    elide: Text.ElideRight
                }
                Caption {
                    text: card.attributes.description
                    visible: text.length > 0
                    maximumLineCount: 4
                    elide: Text.ElideRight
                }
            }
        }
        Caption {
            objectName: "linkPreviewStatus"
            visible: card.attributes.status !== UrlAttributes.Ready
            text: card.attributes.status === UrlAttributes.Loading ? qsTr("Loading website metadata…") : card.attributes.status === UrlAttributes.Failed ? card.attributes.error : qsTr("Load the title, description and an available same-site image directly from this website.")
            color: card.attributes.status === UrlAttributes.Failed ? card.theme.statusWarning : card.theme.contentSecondary
        }
        RowLayout {
            Layout.fillWidth: true
            ViewButton {
                objectName: "loadLinkPreview"
                theme: card.theme
                text: card.attributes.status === UrlAttributes.Loading ? qsTr("Cancel preview") : card.attributes.status === UrlAttributes.Failed ? qsTr("Try again") : qsTr("Load preview")
                visible: card.attributes.status !== UrlAttributes.Ready
                enabled: card.url.toString().length > 0
                role: ViewButton.Normal
                onClicked: {
                    if (card.attributes.status === UrlAttributes.Loading)
                        card.attributes.reset();
                    else
                        card.attributes.load(card.url);
                }
            }
            ViewButton {
                theme: card.theme
                role: ViewButton.Quiet
                text: qsTr("Open link")
                visible: card.showOpen
                enabled: card.url.toString().length > 0
                onClicked: card.openRequested(card.url)
            }
            Item {
                Layout.fillWidth: true
            }
        }
    }
}
