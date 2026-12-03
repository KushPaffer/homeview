import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Glyphs.js" as Glyphs

// One tile: an entity's icon, name, and state, and the controls that fit
// what it is. In edit mode the controls rest and the tile can be moved,
// widened, and removed instead.
Rectangle {
    id: tile

    property var entity: ({})
    property bool editing: false
    property bool selected: false
    property bool canWiden: true
    // Off when the tiles already sit under their room's heading.
    property bool showArea: true
    property int index: 0
    property int count: 1

    signal act(string action, string value)
    signal removeRequested()
    signal moveRequested(int toIndex)
    signal widenRequested()
    signal picked()
    // A right click on a room asks for its single lights.
    signal membersRequested()
    readonly property bool hasMembers: !!entity.memberStates && entity.memberStates.length > 0

    readonly property bool missing: entity.missing === true
    readonly property bool available: !missing && entity.available === true
    readonly property bool on: entity.on === true
    readonly property string kind: missing ? "missing" : entity.kind || "sensor"
    readonly property color accent: theme.accent
    readonly property color fg: "#f2f2f2"
    readonly property color dim: "#8a8a93"

    // A thermostat's target follows clicks at once and is sent when they stop.
    property real pendingTarget: NaN
    // Unlocking takes a second click, so a stray one never opens the door.
    property bool unlockArmed: false
    // A scene leaves no state to show, so the tile says it ran.
    property bool ran: false
    Timer { id: ranTimer; interval: 2500; onTriggered: tile.ran = false }

    function num(value, decimals) {
        return (translator.language, Number(value).toLocaleString(Qt.locale(), 'f', decimals))
    }
    function temp(value) {
        return num(value, Math.round(value) === value ? 0 : 1) + " " + (entity.unit || "°C")
    }

    radius: theme.radius
    color: (on || ran) && available ? Qt.rgba(accent.r, accent.g, accent.b, 0.13) : "#16161a"
    border.width: selected ? 2 : 1
    border.color: selected ? accent : on && available ? Qt.rgba(accent.r, accent.g, accent.b, 0.45) : "#24242a"
    Behavior on color { ColorAnimation { duration: 140 } }

    // The tile itself is the main button: switch, run, play, open.
    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        cursorShape: tile.editing || tile.primaryAction() !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor
        onClicked: function(mouse) {
            if (mouse.button === Qt.RightButton) {
                if (!tile.editing && tile.hasMembers)
                    tile.membersRequested()
                return
            }
            if (tile.editing)
                tile.picked()
            else if (tile.primaryAction() !== "") {
                tile.act(tile.primaryAction(), "")
                if (tile.kind === "action") {
                    tile.ran = true
                    ranTimer.restart()
                }
            }
        }
    }

    function primaryAction() {
        if (!available)
            return ""
        if (kind === "toggle" || kind === "action" || kind === "cover")
            return "toggle"
        if (kind === "media")
            return "playpause"
        return ""
    }

    Rectangle {
        anchors.fill: parent
        radius: parent.radius
        color: "white"
        opacity: area.containsMouse && (tile.editing || tile.primaryAction() !== "") ? (area.pressed ? 0.07 : 0.035) : 0
        // Fades rather than switches: the DisplayLink-attached monitor
        // flickers on sudden small redraws.
        Behavior on opacity { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }
    }

    ColumnLayout {
        anchors { fill: parent; margins: 14 }
        spacing: 6
        opacity: tile.available || tile.editing ? 1 : 0.5

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Text {
                text: Glyphs.forEntity(tile.entity)
                color: tile.on && tile.available ? tile.accent : tile.missing ? "#ff6b6b" : tile.fg
                font.family: "JetBrainsMono Nerd Font"
                font.pixelSize: 22
            }
            Item { Layout.fillWidth: true }
            Text {
                visible: !tile.editing
                Layout.maximumWidth: tile.width * 0.55
                textFormat: Text.PlainText
                text: tile.stateText()
                color: tile.on && tile.available ? tile.accent : tile.dim
                font.pixelSize: 12
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
        }

        Column {
            Layout.fillWidth: true
            spacing: 1
            Text {
                width: parent.width
                textFormat: Text.PlainText
                text: tile.missing ? tile.entity.id : tile.entity.name || ""
                color: tile.fg
                font.pixelSize: 14
                font.weight: Font.DemiBold
                wrapMode: Text.Wrap
                maximumLineCount: 1
                elide: Text.ElideRight
            }
            // The room, since several things are often called the same.
            Text {
                width: parent.width
                visible: text !== "" && !tile.editing
                textFormat: Text.PlainText
                text: tile.hasMembers ? qsTr("%n light(s) · right-click for each", "", tile.entity.memberStates.length)
                    : tile.showArea ? tile.entity.area || "" : ""
                color: tile.dim
                font.pixelSize: 11
                elide: Text.ElideRight
            }
        }

        Item { Layout.fillHeight: true }

        Loader {
            Layout.fillWidth: true
            visible: !tile.editing
            enabled: tile.available && !tile.editing
            sourceComponent: tile.missing ? missingControls
                           : tile.kind === "toggle" && tile.entity.domain === "light" && tile.entity.dimmable ? lightControls
                           : tile.kind === "climate" ? climateControls
                           : tile.kind === "cover" ? coverControls
                           : tile.kind === "media" ? mediaControls
                           : tile.kind === "lock" ? lockControls
                           : tile.kind === "sensor" ? sensorValue
                           : null
        }
    }

    // Edit mode: move, widen, remove.
    Row {
        visible: tile.editing
        anchors { right: parent.right; top: parent.top; margins: 8 }
        spacing: 2
        EditButton { glyph: Glyphs.left; tip: qsTr("Move back"); enabled: tile.index > 0; onClicked: tile.moveRequested(tile.index - 1) }
        EditButton { glyph: Glyphs.right; tip: qsTr("Move forward"); enabled: tile.index < tile.count - 1; onClicked: tile.moveRequested(tile.index + 1) }
        EditButton { glyph: Glyphs.widen; tip: qsTr("Wide or narrow"); visible: tile.canWiden; checked: tile.entity.size === "wide"; onClicked: tile.widenRequested() }
        EditButton { glyph: Glyphs.close; tip: qsTr("Remove tile"); danger: true; onClicked: tile.removeRequested() }
    }

    Text {
        visible: tile.editing
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 14 }
        textFormat: Text.PlainText
        text: tile.selected ? qsTr("Now click where it should go") : tile.missing ? qsTr("Home Assistant no longer has this") : tile.entity.id
        color: tile.selected ? tile.accent : tile.dim
        font.pixelSize: 11
        elide: Text.ElideMiddle
    }

    Timer { id: disarm; interval: 3000; onTriggered: tile.unlockArmed = false }
    Timer {
        id: sendTarget
        interval: 700
        onTriggered: {
            tile.act("temperature", String(tile.pendingTarget))
            clearTarget.restart()
        }
    }
    // Shows the sent value until Home Assistant reports it back.
    Timer { id: clearTarget; interval: 4000; onTriggered: tile.pendingTarget = NaN }

    function stateText() {
        if (missing) return qsTr("Missing")
        const s = entity.state, dc = entity.deviceClass || ""
        if (s === "unavailable") return qsTr("Unavailable")
        if (s === "unknown" && kind !== "action") return qsTr("Unknown")
        // Sent, but Home Assistant hasn't reported it yet.
        if (entity.pending === true) return on ? qsTr("Turning on…") : qsTr("Turning off…")
        switch (kind) {
        case "toggle":
            if (entity.domain === "light" && on && entity.dimmable) return num(entity.brightness, 0) + " %"
            return on ? qsTr("On") : qsTr("Off")
        case "climate": return climateMode(s)
        case "cover":
            if (entity.position !== undefined && s === "open") return qsTr("Open %1 %").arg(num(entity.position, 0))
            return { open: qsTr("Open"), closed: qsTr("Closed"), opening: qsTr("Opening"), closing: qsTr("Closing") }[s] || s
        case "media":
            return { playing: qsTr("Playing"), paused: qsTr("Paused"), idle: qsTr("Idle"), off: qsTr("Off"),
                     on: qsTr("On"), standby: qsTr("Standby"), buffering: qsTr("Loading") }[s] || s
        case "lock":
            return { locked: qsTr("Locked"), unlocked: qsTr("Unlocked"), locking: qsTr("Locking"),
                     unlocking: qsTr("Unlocking"), jammed: qsTr("Jammed"), open: qsTr("Open") }[s] || s
        case "action":
            if (ran) return qsTr("Activated")
            return entity.domain === "script" && on ? qsTr("Running") : ""
        }
        if (entity.domain === "binary_sensor") {
            if (["door", "window", "opening", "garage_door"].indexOf(dc) >= 0) return on ? qsTr("Open") : qsTr("Closed")
            if (["motion", "occupancy", "presence"].indexOf(dc) >= 0) return on ? qsTr("Detected") : qsTr("Clear")
            return on ? qsTr("On") : qsTr("Off")
        }
        if (entity.domain === "person" || entity.domain === "device_tracker")
            return s === "home" ? qsTr("Home") : s === "not_home" ? qsTr("Away") : s
        if (entity.domain === "sun")
            return s === "above_horizon" ? qsTr("Up") : qsTr("Down")
        return ""
    }
    function climateMode(s) {
        return { off: qsTr("Off"), heat: qsTr("Heating"), cool: qsTr("Cooling"), auto: qsTr("Auto"),
                 heat_cool: qsTr("Heat and cool"), dry: qsTr("Drying"), fan_only: qsTr("Fan") }[s] || s
    }
    function sensorText() {
        const s = entity.state
        if (entity.current !== undefined) return temp(entity.current)
        const n = Number(s)
        if (s !== "" && isFinite(n)) {
            const decimals = Math.abs(n) >= 100 || Math.round(n) === n ? 0 : 1
            return num(n, decimals) + (entity.unit ? " " + entity.unit : "")
        }
        if (entity.domain === "binary_sensor" || entity.domain === "person" || entity.domain === "device_tracker"
                || entity.domain === "sun")
            return ""
        return s + (entity.unit ? " " + entity.unit : "")
    }

    Component {
        id: missingControls
        Text {
            textFormat: Text.PlainText
            text: qsTr("Home Assistant no longer has this")
            color: "#ff6b6b"
            font.pixelSize: 12
            wrapMode: Text.Wrap
        }
    }

    Component {
        id: sensorValue
        Text {
            textFormat: Text.PlainText
            text: tile.sensorText()
            color: tile.fg
            font.pixelSize: 24
            font.weight: Font.DemiBold
            elide: Text.ElideRight
        }
    }

    Component {
        id: lightControls
        Slider {
            id: slider
            from: 0
            to: 100
            stepSize: 1
            padding: 0
            implicitHeight: 24
            Material.accent: tile.accent
            // Follows Home Assistant except while dragged; the tile lives on
            // across refreshes, so a plain binding would break on the first drag.
            Binding on value {
                value: tile.on ? tile.entity.brightness : 0
                when: !slider.pressed
                restoreMode: Binding.RestoreNone
            }
            // Sent when let go, so dragging doesn't flood Home Assistant.
            onPressedChanged: if (!pressed) tile.act("brightness", String(Math.round(value)))
        }
    }

    Component {
        id: climateControls
        RowLayout {
            id: climateRow
            spacing: 6
            readonly property real target: !isNaN(tile.pendingTarget) ? tile.pendingTarget
                                          : tile.entity.target !== undefined ? tile.entity.target : NaN
            Column {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                Text {
                    // Shrinks rather than running under the buttons on a narrow tile.
                    width: parent.width
                    textFormat: Text.PlainText
                    text: tile.entity.current !== undefined ? tile.temp(tile.entity.current) : "–"
                    color: tile.fg
                    font.pixelSize: 22
                    font.weight: Font.DemiBold
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: 13
                }
                Text {
                    visible: !isNaN(climateRow.target)
                    width: parent.width
                    textFormat: Text.PlainText
                    text: qsTr("Target %1").arg(tile.temp(climateRow.target))
                    color: tile.on ? tile.accent : tile.dim
                    font.pixelSize: 12
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: 9
                }
            }
            GlyphButton {
                glyph: Glyphs.minus
                visible: !isNaN(climateRow.target)
                onClicked: tile.nudge(-1)
            }
            GlyphButton {
                glyph: Glyphs.plus
                visible: !isNaN(climateRow.target)
                onClicked: tile.nudge(1)
            }
            GlyphButton {
                glyph: Glyphs.power
                highlighted: tile.on
                onClicked: tile.act("toggle", "")
            }
        }
    }
    function nudge(direction) {
        const base = !isNaN(pendingTarget) ? pendingTarget : entity.target
        const step = entity.step || 0.5
        pendingTarget = Math.max(entity.minTemp, Math.min(entity.maxTemp, Math.round((base + direction * step) / step) * step))
        clearTarget.stop()
        sendTarget.restart()
    }

    Component {
        id: coverControls
        RowLayout {
            spacing: 6
            Item { Layout.fillWidth: true }
            GlyphButton { glyph: Glyphs.up; onClicked: tile.act("open", "") }
            GlyphButton { glyph: Glyphs.stop; onClicked: tile.act("stop", "") }
            GlyphButton { glyph: Glyphs.down; onClicked: tile.act("close", "") }
        }
    }

    Component {
        id: mediaControls
        RowLayout {
            spacing: 6
            Text {
                Layout.fillWidth: true
                textFormat: Text.PlainText
                text: [tile.entity.title || "", tile.entity.artist || ""].filter(t => t !== "").join(" · ")
                color: tile.dim
                font.pixelSize: 12
                elide: Text.ElideRight
            }
            GlyphButton { glyph: Glyphs.previous; onClicked: tile.act("previous", "") }
            GlyphButton { glyph: Glyphs.playPause; highlighted: tile.on; onClicked: tile.act("playpause", "") }
            GlyphButton { glyph: Glyphs.next; onClicked: tile.act("next", "") }
        }
    }

    Component {
        id: lockControls
        Button {
            flat: true
            Material.roundedScale: theme.radius
            text: tile.entity.state === "locked" ? (tile.unlockArmed ? qsTr("Click again to unlock") : qsTr("Unlock"))
                                                 : qsTr("Lock")
            highlighted: tile.unlockArmed
            Material.accent: tile.accent
            onClicked: {
                if (tile.entity.state !== "locked") {
                    tile.act("lock", "")
                } else if (tile.unlockArmed) {
                    tile.unlockArmed = false
                    tile.act("unlock", "")
                } else {
                    tile.unlockArmed = true
                    disarm.restart()
                }
            }
        }
    }

    component GlyphButton: Rectangle {
        id: gb
        property string glyph
        property bool highlighted: false
        signal clicked()
        implicitWidth: 34
        implicitHeight: 34
        radius: Math.min(17, theme.radius)
        color: highlighted ? Qt.rgba(tile.accent.r, tile.accent.g, tile.accent.b, 0.22)
             : gbArea.containsMouse ? "#2a2a31" : "#202026"
        Behavior on color { ColorAnimation { duration: 180 } }
        Text {
            anchors.centerIn: parent
            text: gb.glyph
            color: gb.highlighted ? tile.accent : tile.fg
            font.family: "JetBrainsMono Nerd Font"
            font.pixelSize: 16
        }
        MouseArea {
            id: gbArea
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: gb.clicked()
        }
    }

    component EditButton: Rectangle {
        id: eb
        property string glyph
        property string tip
        property bool danger: false
        property bool checked: false
        signal clicked()
        width: 28
        height: 28
        radius: Math.min(4, theme.radius)
        opacity: enabled ? 1 : 0.3
        color: checked ? Qt.rgba(tile.accent.r, tile.accent.g, tile.accent.b, 0.25)
             : ebArea.containsMouse ? (danger ? "#4a2226" : "#2c2c33") : "#202026"
        Behavior on color { ColorAnimation { duration: 180 } }
        Text {
            anchors.centerIn: parent
            text: eb.glyph
            color: eb.danger && ebArea.containsMouse ? "#ff6b6b" : eb.checked ? tile.accent : tile.fg
            font.family: "JetBrainsMono Nerd Font"
            font.pixelSize: 15
        }
        MouseArea {
            id: ebArea
            anchors.fill: parent
            hoverEnabled: true
            enabled: eb.enabled
            cursorShape: Qt.PointingHandCursor
            onClicked: eb.clicked()
        }
        ToolTip.visible: ebArea.containsMouse
        ToolTip.text: eb.tip
        ToolTip.delay: 500
    }
}
