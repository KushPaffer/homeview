import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Glyphs.js" as Glyphs

ApplicationWindow {
    id: win
    width: 1120
    height: 780
    minimumWidth: 420
    minimumHeight: 360
    visible: true
    title: "HomeView"
    color: "#0e0e10"

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    readonly property color danger: "#ff6b6b"
    readonly property color good: "#4cd07d"

    property bool helpVisible: false
    property bool settingsOpen: !backend.configured
    // A home without a connection opens its settings; switching to one that
    // has one shows its tiles.
    Connections {
        target: backend
        function onHomesChanged() { if (!backend.configured) win.settingsOpen = true }
        function onConfigChanged() { if (!backend.configured) win.settingsOpen = true }
    }
    property string shownHome: backend.homeId
    onShownHomeChanged: { win.settingsOpen = !backend.configured; win.stopEditing(); win.membersOf = "" }
    property bool editing: false
    property bool pickerOpen: false
    // Which view's tiles are shown while editing: the window's own, or the
    // ones the bar icon opens.
    property string editView: "window"
    readonly property string view: editing ? editView : "window"
    readonly property var tiles: view === "popup" ? backend.popupTiles : backend.windowTiles
    // A tile picked up in edit mode, until a click on another puts it there.
    property string carried: ""

    readonly property int columns: Math.max(1, Math.floor((sectionsColumn.width + 12) / (210 + 12)))
    // Every tile has the same width, even alone in a room.
    readonly property real cellWidth: (sectionsColumn.width - 12 * (columns - 1)) / columns
    function spanWidth(span) { return cellWidth * span + 12 * (span - 1) }

    // Tiles by room, like Home Assistant: floors by level, rooms by name,
    // and within a room the order the user gave them. Off with G.
    property bool grouped: true
    property var tileById: ({})
    property var tileIndex: ({})
    property var sections: []
    property string sectionsKey: ""
    // A room whose single lights are shown, by its tile id.
    property string membersOf: ""

    function rebuild() {
        const byId = {}, index = {}
        tiles.forEach((t, i) => { byId[t.id] = t; index[t.id] = i })
        tileById = byId
        tileIndex = index
        let list
        if (!grouped) {
            list = [{ key: "all", floorTitle: "", title: "", ids: tiles.map(t => t.id) }]
        } else {
            const rooms = []
            const byRoom = {}
            for (const t of tiles) {
                const room = t.area || ""
                if (!byRoom[room]) {
                    byRoom[room] = { area: room, floor: t.floor || "", level: t.floorLevel === undefined ? 1000 : t.floorLevel, ids: [] }
                    rooms.push(byRoom[room])
                }
                byRoom[room].ids.push(t.id)
            }
            rooms.sort((a, b) => {
                if (a.level !== b.level) return a.level - b.level
                if (a.floor !== b.floor) return a.floor.localeCompare(b.floor)
                if ((a.area === "") !== (b.area === "")) return a.area === "" ? 1 : -1
                return a.area.localeCompare(b.area)
            })
            let lastFloor = null
            list = rooms.map(r => {
                const floorTitle = r.floor !== "" && r.floor !== lastFloor ? r.floor : ""
                lastFloor = r.floor
                return { key: r.floor + "/" + r.area, floorTitle: floorTitle,
                         title: r.area !== "" ? r.area : (rooms.length > 1 ? qsTr("Other") : ""), ids: r.ids }
            })
        }
        // Only a different arrangement replaces the blocks.
        const key = JSON.stringify(list)
        if (key !== sectionsKey) {
            sectionsKey = key
            sections = list
        }
    }
    onTilesChanged: rebuild()
    onGroupedChanged: rebuild()
    Component.onCompleted: rebuild()

    function startEditing(which) {
        editView = which || "window"
        editing = true
        carried = ""
    }
    function stopEditing() {
        editing = false
        pickerOpen = false
        carried = ""
    }
    function openPicker() {
        if (!editing) startEditing("window")
        pickerOpen = true
        picker.open()
    }
    function statusColor() {
        return !backend.configured ? "#8a8a93" : !backend.hasData ? "#8a8a93" : backend.online ? good : danger
    }
    function statusText() {
        if (!backend.configured) return qsTr("Not set up")
        if (!backend.hasData) return qsTr("Connecting…")
        return backend.online ? qsTr("Connected") : qsTr("Offline")
    }
    function tileIds() { return tiles.map(t => t.id) }
    function currentHome() { return backend.homes.find(h => h.current) || null }
    function homeTitle(h) { return h ? (h.title || "") : "" }
    function openHomeMenu() { homeMenu.visible ? homeMenu.close() : homeMenu.open() }

    Shortcut { sequence: "?"; context: Qt.ApplicationShortcut; enabled: !win.pickerOpen; onActivated: win.helpVisible = !win.helpVisible }
    Shortcut {
        sequence: "Esc"; context: Qt.ApplicationShortcut
        enabled: win.helpVisible || win.pickerOpen || win.editing || win.membersOf !== "" || (win.settingsOpen && (backend.configured || connection.hasOthers))
        onActivated: {
            if (win.helpVisible) win.helpVisible = false
            else if (win.membersOf !== "") win.membersOf = ""
            else if (win.pickerOpen) win.pickerOpen = false
            else if (win.carried !== "") win.carried = ""
            else if (win.editing) win.stopEditing()
            else connection.cancel()
        }
    }
    Shortcut { sequence: "Q"; context: Qt.ApplicationShortcut; enabled: !win.settingsOpen && !win.pickerOpen; onActivated: Qt.quit() }
    Shortcut { sequences: ["R", "F5"]; context: Qt.ApplicationShortcut; enabled: !win.settingsOpen && !win.pickerOpen; onActivated: backend.refresh() }
    Shortcut { sequence: "S"; context: Qt.ApplicationShortcut; enabled: !win.settingsOpen && !win.pickerOpen; onActivated: { win.stopEditing(); win.settingsOpen = true } }
    Shortcut { sequence: "E"; context: Qt.ApplicationShortcut; enabled: !win.settingsOpen && !win.pickerOpen; onActivated: win.editing ? win.stopEditing() : win.startEditing("window") }
    Shortcut { sequence: "B"; context: Qt.ApplicationShortcut; enabled: !win.settingsOpen && !win.pickerOpen; onActivated: win.startEditing("popup") }
    Shortcut { sequence: "A"; context: Qt.ApplicationShortcut; enabled: !win.settingsOpen && !win.pickerOpen && backend.online; onActivated: win.openPicker() }
    Shortcut { sequence: "G"; context: Qt.ApplicationShortcut; enabled: !win.settingsOpen && !win.pickerOpen; onActivated: win.grouped = !win.grouped }
    Shortcut { sequence: "H"; context: Qt.ApplicationShortcut; enabled: !win.pickerOpen && win.membersOf === ""; onActivated: win.openHomeMenu() }
    Shortcut { sequence: "O"; context: Qt.ApplicationShortcut; enabled: !win.settingsOpen && !win.pickerOpen; onActivated: backend.openInBrowser() }

    // Right-to-left languages mirror the window; the Translator sets the
    // application's layout direction.
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors { fill: parent; margins: 18 }
            spacing: 14

            // Header
            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                HouseIcon {
                    width: 20; height: 20
                    color: "#f2f2f2"
                }
                Text {
                    text: "HomeView"
                    color: "#f2f2f2"
                    font.pixelSize: 22
                    font.weight: Font.DemiBold
                }
                // The home shown; the arrow lists every home to switch to (H).
                Rectangle {
                    id: homeButton
                    Layout.preferredHeight: 28
                    Layout.preferredWidth: Math.min(280, homeRow.implicitWidth + 20)
                    radius: Math.min(6, theme.radius)
                    color: homeArea.containsMouse || homeMenu.visible ? "#1d1d22" : "transparent"
                    Behavior on color { ColorAnimation { duration: 150 } }
                    Row {
                        id: homeRow
                        anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter }
                        spacing: 6
                        Text {
                            width: Math.min(implicitWidth, 230)
                            textFormat: Text.PlainText
                            text: win.homeTitle(win.currentHome()) || backend.locationName || backend.url || qsTr("New home")
                            color: "#a0a0a8"
                            font.pixelSize: 13
                            elide: Text.ElideRight
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        Text {
                            text: homeMenu.visible ? Glyphs.up : Glyphs.down
                            color: "#8a8a93"
                            font.family: "JetBrainsMono Nerd Font"
                            font.pixelSize: 14
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }
                    MouseArea {
                        id: homeArea
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: win.openHomeMenu()
                    }
                    ToolTip.visible: homeArea.containsMouse && !homeMenu.visible
                    ToolTip.delay: 600
                    ToolTip.text: qsTr("Switch home (H)")

                    Menu {
                        id: homeMenu
                        y: homeButton.height + 4
                        width: Math.min(380, win.width - 40)
                        background: Rectangle {
                            implicitWidth: 260
                            color: "#16161a"
                            border.color: "#2a2a31"
                            radius: Math.min(8, theme.radius)
                        }
                        Material.roundedScale: theme.radius
                        Instantiator {
                            model: backend.homes
                            delegate: MenuItem {
                                required property var modelData
                                text: win.homeTitle(modelData) + (modelData.host && win.homeTitle(modelData) !== modelData.host ? "  ·  " + modelData.host : "")
                                checkable: true
                                checked: modelData.current === true
                                onTriggered: { win.stopEditing(); win.membersOf = ""; backend.switchHome(modelData.id) }
                            }
                            onObjectAdded: (index, object) => homeMenu.insertItem(index, object)
                            onObjectRemoved: (index, object) => homeMenu.removeItem(object)
                        }
                        MenuSeparator {}
                        MenuItem {
                            text: qsTr("Add home…")
                            onTriggered: {
                                win.stopEditing()
                                win.membersOf = ""
                                const error = backend.addHome()
                                if (error === "") win.settingsOpen = true
                            }
                        }
                        MenuItem {
                            text: qsTr("Rename or remove…")
                            enabled: backend.configured
                            onTriggered: { win.stopEditing(); win.settingsOpen = true }
                        }
                    }
                }
                Rectangle {
                    visible: backend.configured
                    Layout.preferredHeight: 24
                    Layout.preferredWidth: pillRow.implicitWidth + 20
                    radius: Math.min(12, theme.radius)
                    color: Qt.rgba(win.statusColor().r, win.statusColor().g, win.statusColor().b, 0.14)
                    Row {
                        id: pillRow
                        anchors.centerIn: parent
                        spacing: 6
                        Rectangle {
                            width: 7; height: 7; radius: 3.5
                            anchors.verticalCenter: parent.verticalCenter
                            color: win.statusColor()
                        }
                        Text {
                            text: win.statusText()
                            color: win.statusColor()
                            font.pixelSize: 12
                            font.weight: Font.DemiBold
                        }
                    }
                }
                Item { Layout.fillWidth: true }
                BusyIndicator {
                    running: backend.loading && !backend.hasData
                    Layout.preferredWidth: 22
                    Layout.preferredHeight: 22
                    opacity: running ? 1 : 0
                }
                ToolButton {
                    visible: !win.settingsOpen && backend.configured
                    text: win.editing ? qsTr("Done") : qsTr("Edit")
                    highlighted: win.editing
                    onClicked: win.editing ? win.stopEditing() : win.startEditing("window")
                }
                ToolButton {
                    visible: !win.settingsOpen && backend.configured
                    text: win.grouped ? qsTr("By room") : qsTr("Own order")
                    onClicked: win.grouped = !win.grouped
                    ToolTip.visible: hovered
                    ToolTip.delay: 500
                    ToolTip.text: qsTr("Group by floor and room (G)")
                }
                ToolButton {
                    text: qsTr("Settings")
                    visible: backend.configured && !win.settingsOpen
                    onClicked: { win.stopEditing(); win.settingsOpen = true }
                }
                ToolButton {
                    text: "?"
                    onClicked: win.helpVisible = !win.helpVisible
                }
            }

            // Edit bar: which view, what to do.
            Rectangle {
                visible: win.editing && !win.settingsOpen
                Layout.fillWidth: true
                Layout.preferredHeight: 52
                radius: theme.radius
                color: "#16161a"
                border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)

                RowLayout {
                    anchors { fill: parent; leftMargin: 12; rightMargin: 8 }
                    spacing: 10

                    Row {
                        spacing: 4
                        Repeater {
                            model: [{ view: "window", label: qsTr("Window") }, { view: "popup", label: qsTr("Bar view") }]
                            delegate: Rectangle {
                                required property var modelData
                                readonly property bool current: win.editView === modelData.view
                                width: segText.implicitWidth + 28
                                height: 32
                                radius: Math.min(6, theme.radius)
                                color: current ? theme.accent : segArea.containsMouse ? "#24242b" : "#1d1d22"
                                Text {
                                    id: segText
                                    anchors.centerIn: parent
                                    text: modelData.label
                                    color: parent.current ? theme.accentForeground : "#c8c8cf"
                                    font.pixelSize: 13
                                    font.weight: Font.DemiBold
                                }
                                MouseArea {
                                    id: segArea
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: { win.editView = modelData.view; win.carried = "" }
                                }
                            }
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        text: win.carried !== "" ? qsTr("Click the tile whose place it should take, Esc to cancel")
                                                 : qsTr("Click a tile to pick it up, then click where it should go")
                        color: win.carried !== "" ? theme.accent : "#8a8a93"
                        font.pixelSize: 12
                        elide: Text.ElideRight
                    }
                    Button {
                        text: qsTr("Add tile")
                        enabled: backend.online
                        highlighted: true
                        Material.foreground: theme.accentForeground
                        onClicked: win.openPicker()
                    }
                }
            }

            // Why nothing can be switched.
            Rectangle {
                visible: !win.settingsOpen && backend.configured && backend.hasData && !backend.online
                Layout.fillWidth: true
                Layout.preferredHeight: 38
                radius: Math.min(6, theme.radius)
                color: Qt.rgba(1, 0.42, 0.42, 0.10)
                Text {
                    anchors { fill: parent; leftMargin: 14; rightMargin: 14 }
                    verticalAlignment: Text.AlignVCenter
                    textFormat: Text.PlainText
                    text: backend.errorCode === "auth"
                          ? qsTr("Home Assistant rejected the access token. Press S to paste a new one.")
                          : qsTr("Home Assistant can't be reached: %1").arg(backend.error)
                    color: win.danger
                    font.pixelSize: 13
                    elide: Text.ElideRight
                }
            }

            ConnectionPage {
                id: connection
                visible: win.settingsOpen
                Layout.fillWidth: true
                Layout.fillHeight: true
                onDone: win.settingsOpen = false
                onVisibleChanged: if (visible) load()
            }

            Flickable {
                id: page
                visible: !win.settingsOpen
                Layout.fillWidth: true
                Layout.fillHeight: true
                contentWidth: width
                contentHeight: sectionsColumn.implicitHeight + 4
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { policy: page.contentHeight > page.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }

                Column {
                    id: sectionsColumn
                    // Leaves room for the scroll bar beside the last column.
                    width: page.width - 12
                    spacing: 22

                    // One block per room (with its floor above the first of
                    // its rooms), or a single block when not grouped. The
                    // blocks and tiles stay put between refreshes; only the
                    // states they show change, so nothing flickers.
                    Repeater {
                        model: win.sections
                        delegate: Column {
                            id: section
                            required property var modelData
                            width: sectionsColumn.width
                            spacing: 10

                            Text {
                                visible: section.modelData.floorTitle !== ""
                                topPadding: 4
                                textFormat: Text.PlainText
                                text: section.modelData.floorTitle
                                color: "#f2f2f2"
                                font.pixelSize: 18
                                font.weight: Font.DemiBold
                            }
                            Text {
                                visible: section.modelData.title !== ""
                                textFormat: Text.PlainText
                                text: section.modelData.title
                                color: "#8a8a93"
                                font.pixelSize: 11
                                font.weight: Font.DemiBold
                                font.letterSpacing: 1.2
                                font.capitalization: Font.AllUppercase
                            }

                            // As wide as its tiles, so a short row keeps the gaps.
                            GridLayout {
                                columns: win.columns
                                columnSpacing: 12
                                rowSpacing: 12

                                Repeater {
                                    model: section.modelData.ids
                                    delegate: EntityTile {
                                        id: tileItem
                                        required property string modelData
                                        readonly property string tileId: modelData
                                        readonly property int place: win.tileIndex[tileId] === undefined ? 0 : win.tileIndex[tileId]
                                        entity: win.tileById[tileId] || ({ id: tileId, missing: true })
                                        showArea: !win.grouped
                                        readonly property int span: win.view === "window" && entity.size === "wide" ? Math.min(2, win.columns) : 1
                                        Layout.preferredWidth: win.spanWidth(span)
                                        Layout.preferredHeight: 152
                                        Layout.columnSpan: span
                                        editing: win.editing
                                        canWiden: win.view === "window"
                                        // Arrows move within the block the tile is shown in.
                                        index: section.modelData.ids.indexOf(tileId)
                                        count: section.modelData.ids.length
                                        selected: win.carried === tileId
                                        onAct: function(action, value) { backend.call(tileId, action, value) }
                                        onRemoveRequested: backend.removeTile(win.view, tileId)
                                        onMoveRequested: function(to) {
                                            backend.moveTile(win.view, tileId, win.tileIndex[section.modelData.ids[to]])
                                        }
                                        onWidenRequested: backend.setTileSize(win.view, tileId, entity.size === "wide" ? "normal" : "wide")
                                        onMembersRequested: win.membersOf = tileId
                                        onPicked: {
                                            if (win.carried === "") {
                                                win.carried = tileId
                                            } else {
                                                if (win.carried !== tileId)
                                                    backend.moveTile(win.view, win.carried, place)
                                                win.carried = ""
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // In edit mode, a last cell adds a tile.
                    GridLayout {
                        visible: win.editing && backend.online
                        columns: win.columns
                        columnSpacing: 12
                        Rectangle {
                            Layout.preferredWidth: win.cellWidth
                            Layout.preferredHeight: 152
                            radius: theme.radius
                            color: addArea.containsMouse ? "#18181d" : "transparent"
                            border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, addArea.containsMouse ? 0.7 : 0.35)
                            Column {
                                anchors.centerIn: parent
                                spacing: 6
                                Text {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: Glyphs.plus
                                    color: theme.accent
                                    font.family: "JetBrainsMono Nerd Font"
                                    font.pixelSize: 26
                                }
                                Text {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: qsTr("Add tile")
                                    color: "#c8c8cf"
                                    font.pixelSize: 13
                                }
                            }
                            MouseArea {
                                id: addArea
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: win.openPicker()
                            }
                        }
                    }
                }

                // Nothing laid out yet.
                Column {
                    visible: win.tiles.length === 0 && !win.editing && backend.online
                    anchors.centerIn: parent
                    spacing: 14
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: qsTr("No tiles yet")
                        color: "#f2f2f2"
                        font.pixelSize: 18
                        font.weight: Font.DemiBold
                    }
                    Button {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: qsTr("Add tiles")
                        highlighted: true
                        Material.foreground: theme.accentForeground
                        onClicked: win.openPicker()
                    }
                }
            }
        }

        // A failed switch says why, for a few seconds.
        Rectangle {
            visible: backend.actionError !== ""
            anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 24 }
            width: Math.min(parent.width - 48, errorText.implicitWidth + 32)
            height: 40
            radius: Math.min(8, theme.radius)
            color: "#2a1618"
            border.color: "#5a2a2e"
            Text {
                id: errorText
                anchors { fill: parent; leftMargin: 16; rightMargin: 16 }
                verticalAlignment: Text.AlignVCenter
                textFormat: Text.PlainText
                text: backend.actionError
                color: win.danger
                font.pixelSize: 13
                elide: Text.ElideRight
            }
        }

        MembersSheet {
            anchors.fill: parent
            visible: win.membersOf !== ""
            group: win.tileById[win.membersOf] || ({})
            onClose: win.membersOf = ""
        }

        EntityPicker {
            id: picker
            anchors.fill: parent
            visible: win.pickerOpen
            view: win.editView
            present: win.tileIds()
            onClose: win.pickerOpen = false
            onToggled: function(id) {
                if (present.indexOf(id) >= 0) backend.removeTile(win.editView, id)
                else backend.addTile(win.editView, id)
            }
        }

        HelpOverlay {
            anchors.fill: parent
            visible: win.helpVisible
            onClose: win.helpVisible = false
        }
    }
}
