import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Glyphs.js" as Glyphs

// The single lights of a room (a Hue room or light group), each with its
// own switch and brightness, opened with a right click on the room's tile.
Rectangle {
    id: sheet

    property var group: ({})
    readonly property var members: group.memberStates || []
    signal close()

    color: "#cc0b0b0d"

    function num(value, decimals) {
        return (translator.language, Number(value).toLocaleString(Qt.locale(), 'f', decimals))
    }

    MouseArea { anchors.fill: parent; onClicked: sheet.close() }

    Rectangle {
        anchors.centerIn: parent
        width: Math.min(520, parent.width - 48)
        height: Math.min(list.contentHeight + 110, parent.height - 48)
        color: "#16161a"
        border.color: "#2a2a31"
        radius: theme.radius

        MouseArea { anchors.fill: parent }

        ColumnLayout {
            anchors { fill: parent; margins: 20 }
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Text {
                    text: Glyphs.forEntity(sheet.group)
                    color: sheet.group.on ? theme.accent : "#f2f2f2"
                    font.family: "JetBrainsMono Nerd Font"
                    font.pixelSize: 22
                }
                Column {
                    Layout.fillWidth: true
                    Text {
                        width: parent.width
                        textFormat: Text.PlainText
                        text: sheet.group.name || ""
                        color: "#f2f2f2"
                        font.pixelSize: 17
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }
                    Text {
                        width: parent.width
                        textFormat: Text.PlainText
                        text: qsTr("%n light(s)", "", sheet.members.length) + (sheet.group.area ? " · " + sheet.group.area : "")
                        color: "#8a8a93"
                        font.pixelSize: 12
                        elide: Text.ElideRight
                    }
                }
                Switch {
                    // A click flips the switch at once; Home Assistant's
                    // answer sets it again, so the binding must survive that.
                    Binding on checked { value: sheet.group.on === true; restoreMode: Binding.RestoreNone }
                    Material.accent: theme.accent
                    // The tile's own state decides, so a quick second click switches back.
                    onToggled: backend.call(sheet.group.id, checked ? "on" : "off", "")
                }
            }

            ListView {
                id: list
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 4
                // By count, so rows stay put while their states refresh.
                model: sheet.members.length
                ScrollBar.vertical: ScrollBar {}
                delegate: Rectangle {
                    id: row
                    required property int index
                    readonly property var light: sheet.members[index] || ({})
                    readonly property bool available: light.available === true
                    width: ListView.view.width
                    height: light.dimmable ? 76 : 50
                    radius: Math.min(6, theme.radius)
                    color: light.on && available ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.10) : "#1b1b20"

                    ColumnLayout {
                        anchors { fill: parent; leftMargin: 12; rightMargin: 6; topMargin: 4; bottomMargin: 4 }
                        spacing: 0
                        opacity: row.available ? 1 : 0.45

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            Text {
                                text: Glyphs.forEntity(row.light)
                                color: row.light.on && row.available ? theme.accent : "#c8c8cf"
                                font.family: "JetBrainsMono Nerd Font"
                                font.pixelSize: 18
                            }
                            Column {
                                Layout.fillWidth: true
                                Text {
                                    width: parent.width
                                    textFormat: Text.PlainText
                                    text: row.light.name || row.light.id || ""
                                    color: "#f2f2f2"
                                    font.pixelSize: 13
                                    elide: Text.ElideRight
                                }
                                Text {
                                    width: parent.width
                                    textFormat: Text.PlainText
                                    // Several lights often share a name, so the id tells them apart.
                                    text: !row.available ? qsTr("Unavailable")
                                        : row.light.pending === true ? (row.light.on ? qsTr("Turning on…") : qsTr("Turning off…")) + " · " + (row.light.id || "")
                                        : (row.light.on && row.light.dimmable ? sheet.num(row.light.brightness, 0) + " % · " : "") + (row.light.id || "")
                                    color: "#6f6f78"
                                    font.pixelSize: 11
                                    elide: Text.ElideMiddle
                                }
                            }
                            Switch {
                                enabled: row.available
                                Binding on checked { value: row.light.on === true; restoreMode: Binding.RestoreNone }
                                Material.accent: theme.accent
                                onToggled: backend.call(row.light.id, checked ? "on" : "off", "")
                            }
                        }
                        Slider {
                            id: slider
                            visible: row.light.dimmable === true
                            enabled: row.available
                            Layout.fillWidth: true
                            Layout.rightMargin: 8
                            from: 0
                            to: 100
                            stepSize: 1
                            padding: 0
                            implicitHeight: 22
                            Material.accent: theme.accent
                            Binding on value {
                                value: row.light.on ? row.light.brightness : 0
                                when: !slider.pressed
                                restoreMode: Binding.RestoreNone
                            }
                            onPressedChanged: if (!pressed) backend.call(row.light.id, "brightness", String(Math.round(value)))
                        }
                    }
                }
            }
        }
    }
}
