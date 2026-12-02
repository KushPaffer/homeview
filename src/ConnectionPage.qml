import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// Where Home Assistant is and the access token to sign in with.
Item {
    id: page
    signal done()

    readonly property var home: backend.homes.find(h => h.current) || ({})
    // Other homes to go back to, which a new home's Cancel and Remove need.
    readonly property bool hasOthers: backend.homes.some(h => !h.current)
    property bool removeArmed: false
    // Another home shown while this page is open shows that home's settings.
    readonly property string forHome: backend.homeId
    onForHomeChanged: if (visible) load()

    function load() {
        urlField.text = backend.url
        tokenField.text = ""
        nameField.text = home.label || ""
        message.text = ""
        removeArmed = false
        urlField.forceActiveFocus()
    }
    function cancel() {
        // A home added a moment ago and never connected isn't kept.
        if (!backend.configured && page.hasOthers) backend.removeHome(backend.homeId)
        page.done()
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
                text: !backend.configured && page.hasOthers ? qsTr("Add a home") : qsTr("Connect Home Assistant")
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

            TextField {
                id: nameField
                Layout.fillWidth: true
                // Many Home Assistants are just called "Home".
                placeholderText: page.home.name ? qsTr("Name in HomeView (Home Assistant calls it %1)").arg(page.home.name)
                                                : qsTr("Name in HomeView, such as Office (optional)")
                maximumLength: 64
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
                Button {
                    // Two clicks, since it deletes the home's connection and tiles.
                    text: page.removeArmed ? qsTr("Click again to remove") : qsTr("Remove this home")
                    flat: true
                    visible: backend.configured && page.hasOthers
                    Material.foreground: "#ff6b6b"
                    Material.roundedScale: theme.radius
                    onClicked: {
                        if (!page.removeArmed) { page.removeArmed = true; disarmRemove.restart(); return }
                        page.removeArmed = false
                        message.text = backend.removeHome(backend.homeId)
                        if (message.text === "") page.done()
                    }
                    Timer { id: disarmRemove; interval: 3000; onTriggered: page.removeArmed = false }
                }
                Item { Layout.fillWidth: true }
                Button {
                    text: qsTr("Cancel")
                    flat: true
                    visible: backend.configured || page.hasOthers
                    Material.roundedScale: theme.radius
                    onClicked: page.cancel()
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
        let error = backend.save(urlField.text, tokenField.text)
        if (error === "") error = backend.renameHome(backend.homeId, nameField.text)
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
