// Nerd Font (Material Design Icons) glyphs for a tile, by what it shows.
.pragma library

function forEntity(e) {
    if (!e || e.missing) return "\u{F0028}"            // alert-circle
    const d = e.domain, dc = e.deviceClass || "", on = e.on
    switch (d) {
    case "light":
        if (e.group) return on ? "\u{F1253}" : "\u{F1254}"  // lightbulb-group / -outline
        return on ? "\u{F0335}" : "\u{F0336}"  // lightbulb / -outline
    case "switch":
    case "input_boolean": return on ? "\u{F0521}" : "\u{F0522}"  // toggle-switch / -off
    case "fan": return "\u{F0210}"
    case "climate":
    case "water_heater": return "\u{F0393}"           // thermostat
    case "cover": return on ? "\u{F111C}" : "\u{F111B}"  // window-shutter-open / window-shutter
    case "lock": return on ? "\u{F033F}" : "\u{F033E}"   // lock-open / lock
    case "media_player": return on ? "\u{F040A}" : "\u{F04C3}"  // play / speaker
    case "scene": return "\u{F03D8}"                  // palette
    case "script": return "\u{F0BC2}"                 // script-text
    case "automation": return "\u{F06A9}"             // robot
    case "button":
    case "input_button": return "\u{F12A8}"           // gesture-tap-button
    case "person":
    case "device_tracker": return "\u{F0004}"         // account
    case "weather": return "\u{F0595}"                // weather-partly-cloudy
    case "sun": return "\u{F05A8}"                    // white-balance-sunny
    case "binary_sensor":
        if (dc === "motion" || dc === "occupancy" || dc === "presence") return "\u{F0D91}"
        if (dc === "door" || dc === "window" || dc === "opening" || dc === "garage_door") return "\u{F081A}"
        return "\u{F0208}"                            // eye
    case "sensor":
        if (dc === "temperature") return "\u{F050F}"  // thermometer
        if (dc === "humidity" || dc === "moisture") return "\u{F058E}"  // water-percent
        if (dc === "power" || dc === "energy" || dc === "current" || dc === "voltage") return "\u{F0241}"  // flash
        if (dc === "battery") return "\u{F0079}"      // battery
        return "\u{F029A}"                            // gauge
    }
    return "\u{F02DC}"                                // home
}

const pencil = "\u{F03EB}"
const close = "\u{F0156}"
const plus = "\u{F0415}"
const minus = "\u{F0374}"
const left = "\u{F0141}"
const right = "\u{F0142}"
const up = "\u{F0143}"
const down = "\u{F0140}"
const stop = "\u{F04DB}"
const playPause = "\u{F040E}"
const next = "\u{F04AD}"
const previous = "\u{F04AE}"
const power = "\u{F0425}"
const widen = "\u{F084E}"
const openExternal = "\u{F03CC}"
const search = "\u{F0349}"
const settings = "\u{F0493}"
