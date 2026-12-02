import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Glyphs.js" as Glyphs

// Every entity Home Assistant has, searchable; a click adds it as a tile to
// the view being edited, or takes it off again.
Rectangle {
    id: picker

    property string view: "window"
    property var present: []   // ids already on the view
    // Settings, diagnostics, and plumbing stay out unless asked for.
    property bool showTechnical: false
    signal toggled(string id)
    signal close()

    color: "#cc0b0b0d"

    readonly property var matches: {
        const q = search.text.trim().toLowerCase()
        const words = q.split(/\s+/).filter(w => w !== "")
        return backend.entities.filter(e => {
            if (e.technical && !picker.showTechnical) return false
            const hay = (e.name + " " + e.id + " " + (e.area || "")).toLowerCase()
            return words.every(w => hay.indexOf(w) >= 0)
        }).slice(0, 400)
    }

    function open() {
        search.text = ""
        list.currentIndex = 0
        search.forceActiveFocus()
    }

    MouseArea { anchors.fill: parent; onClicked: picker.close() }

    Rectangle {
        anchors.centerIn: parent
        width: Math.min(560, parent.width - 48)
        height: Math.min(640, parent.height - 48)
        color: "#16161a"
        border.color: "#2a2a31"
        radius: theme.radius

        MouseArea { anchors.fill: parent }

        ColumnLayout {
            anchors { fill: parent; margins: 20 }
            spacing: 12

            Text {
                text: picker.view === "popup" ? qsTr("Tiles in the bar view") : qsTr("Tiles in the window")
                color: "#f2f2f2"
                font.pixelSize: 17
                font.weight: Font.DemiBold
            }

            TextField {
                id: search
                Layout.fillWidth: true
                placeholderText: qsTr("Search lights, switches, sensors…")
                Material.accent: theme.accent
                Material.roundedScale: theme.radius
                Keys.onDownPressed: list.incrementCurrentIndex()
                Keys.onUpPressed: list.decrementCurrentIndex()
                Keys.onReturnPressed: if (list.currentItem) picker.toggled(picker.matches[list.currentIndex].id)
                Keys.onEnterPressed: if (list.currentItem) picker.toggled(picker.matches[list.currentIndex].id)
                Keys.onEscapePressed: picker.close()
                onTextChanged: list.currentIndex = 0
            }

            ListView {
                id: list
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: picker.matches
                highlightMoveDuration: 0
                ScrollBar.vertical: ScrollBar {}
                delegate: Rectangle {
                    id: row
                    required property var modelData
                    required property int index
                    readonly property bool added: picker.present.indexOf(modelData.id) >= 0
                    width: ListView.view.width
                    height: 46
                    radius: Math.min(6, theme.radius)
                    color: ListView.isCurrentItem || rowArea.containsMouse ? "#22222a" : "transparent"
                    Behavior on color { ColorAnimation { duration: 150 } }
                    RowLayout {
                        anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                        spacing: 12
                        Text {
                            text: Glyphs.forEntity(row.modelData)
                            color: row.added ? theme.accent : "#c8c8cf"
                            font.family: "JetBrainsMono Nerd Font"
                            font.pixelSize: 18
                            Layout.preferredWidth: 22
                        }
                        Column {
                            Layout.fillWidth: true
                            Text {
                                width: parent.width
                                textFormat: Text.PlainText
                                text: row.modelData.name
                                color: "#f2f2f2"
                                font.pixelSize: 13
                                elide: Text.ElideRight
                            }
                            Text {
                                width: parent.width
                                textFormat: Text.PlainText
                                text: (row.modelData.area ? row.modelData.area + " · " : "") + row.modelData.id
                                color: "#6f6f78"
                                font.pixelSize: 11
                                elide: Text.ElideRight
                            }
                        }
                        Text {
                            text: row.added ? Glyphs.close : Glyphs.plus
                            color: row.added ? "#ff6b6b" : theme.accent
                            font.family: "JetBrainsMono Nerd Font"
                            font.pixelSize: 16
                        }
                    }
                    MouseArea {
                        id: rowArea
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: picker.toggled(row.modelData.id)
                    }
                }
            }

            CheckBox {
                text: qsTr("Show settings and diagnostics too")
                checked: picker.showTechnical
                Material.accent: theme.accent
                onToggled: picker.showTechnical = checked
                padding: 0
                font.pixelSize: 12
            }

            Text {
                Layout.fillWidth: true
                textFormat: Text.PlainText
                text: backend.entities.length === 0 ? qsTr("No entities yet. Is Home Assistant connected?")
                                                    : qsTr("Click or press Enter to add or remove · Esc closes")
                color: "#6f6f78"
                font.pixelSize: 11
                wrapMode: Text.Wrap
            }
        }
    }
}
