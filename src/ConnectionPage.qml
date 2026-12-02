import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// Where Home Assistant is and the access token to sign in with.
Item {
    id: page
    signal done()

    function load() {
        urlField.text = backend.url
        tokenField.text = ""
        message.text = ""
        urlField.forceActiveFocus()
    }
    Component.onCompleted: load()

    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        y: Math.max(0, (parent.height - height) / 3)
        width: Math.min(560, parent.width)
        height: form.implicitHeight + 56
        color: "#16161a"
        border.color: "#24242a"
        radius: theme.radius

        ColumnLayout {
            id: form
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 28 }
            spacing: 14

            Text {
                text: qsTr("Connect Home Assistant")
                color: "#f2f2f2"
                font.pixelSize: 20
                font.weight: Font.DemiBold
            }
            Text {
                Layout.fillWidth: true
                text: qsTr("In Home Assistant, open your profile, go to Security, and create a long-lived access token at the bottom. Paste it here. It is stored only on this computer, readable only by you.")
                color: "#a0a0a8"
                font.pixelSize: 13
                wrapMode: Text.Wrap
                lineHeight: 1.2
            }

            TextField {
                id: urlField
                Layout.fillWidth: true
                placeholderText: qsTr("Address, such as http://homeassistant.local:8123")
                Material.accent: theme.accent
                Material.roundedScale: theme.radius
                inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase
                onAccepted: tokenField.forceActiveFocus()
            }
            TextField {
                id: tokenField
                Layout.fillWidth: true
                placeholderText: backend.hasToken ? qsTr("Access token (leave empty to keep the saved one)")
                                                  : qsTr("Long-lived access token")
                echoMode: TextInput.Password
                Material.accent: theme.accent
                Material.roundedScale: theme.radius
                onAccepted: page.submit()
            }

            Text {
                id: message
                Layout.fillWidth: true
                visible: text !== ""
                textFormat: Text.PlainText
                color: "#ff6b6b"
                font.pixelSize: 13
                wrapMode: Text.Wrap
            }

            // After saving, whether Home Assistant answered.
            Text {
                Layout.fillWidth: true
                visible: backend.configured && backend.hasData && message.text === ""
                textFormat: Text.PlainText
                text: backend.online ? qsTr("Connected: %n entities", "", backend.entities.length)
                                     : qsTr("Not connected: %1").arg(backend.error)
                color: backend.online ? "#4cd07d" : "#ff6b6b"
                font.pixelSize: 13
                wrapMode: Text.Wrap
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 4
                spacing: 8
                Item { Layout.fillWidth: true }
                Button {
                    text: qsTr("Cancel")
                    flat: true
                    visible: backend.configured
                    Material.roundedScale: theme.radius
                    onClicked: page.done()
                }
                Button {
                    text: qsTr("Connect")
                    highlighted: true
                    Material.accent: theme.accent
                    Material.foreground: theme.accentForeground
                    Material.roundedScale: theme.radius
                    onClicked: page.submit()
                }
            }
        }
    }

    function submit() {
        const error = backend.save(urlField.text, tokenField.text)
        message.text = error
        if (error === "") {
            tokenField.text = ""
            closeWhenOnline.restart()
        }
    }
    // Back to the tiles once Home Assistant answers.
    Timer {
        id: closeWhenOnline
        interval: 250
        repeat: true
        property int tries: 0
        onTriggered: {
            if (backend.online) { stop(); page.done() }
            else if (backend.hasData || ++tries > 40) { stop(); tries = 0 }
        }
    }
}
