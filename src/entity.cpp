#include "entity.h"

#include <QHash>
#include <algorithm>
#include <functional>
#include <QRegularExpression>
#include <QSet>
#include <cmath>

namespace Entity {

namespace {

QString clip(const QString &text, int length) {
    QString t = text.simplified();
    return t.size() > length ? t.left(length - 1) + QStringLiteral("…") : t;
}

const QSet<QString> &toggleDomains() {
    static const QSet<QString> domains{"light", "switch", "fan", "input_boolean", "automation",
                                       "siren", "humidifier", "group", "remote"};
    return domains;
}

QString kindOf(const QString &domain) {
    if (toggleDomains().contains(domain))
        return "toggle";
    if (domain == "climate" || domain == "water_heater")
        return "climate";
    if (domain == "cover")
        return "cover";
    if (domain == "media_player")
        return "media";
    if (domain == "lock")
        return "lock";
    if (domain == "scene" || domain == "script" || domain == "button" || domain == "input_button")
        return "action";
    return "sensor";
}

bool number(const QJsonValue &v, double *out) {
    if (v.isDouble()) {
        *out = v.toDouble();
        return std::isfinite(*out);
    }
    if (v.isString()) {
        bool ok = false;
        *out = v.toString().toDouble(&ok);
        return ok && std::isfinite(*out);
    }
    return false;
}

} // namespace

bool isValidId(const QString &id) {
    static const QRegularExpression valid("^[a-z0-9_]{1,64}\\.[a-z0-9_]{1,191}$");
    return valid.match(id).hasMatch();
}

bool isTechnicalDomain(const QString &domain) {
    static const QSet<QString> domains{"update", "text", "number", "select", "event", "conversation", "tts",
                                       "stt", "notify", "todo", "zone", "wake_word", "assist_satellite",
                                       "ai_task", "image", "input_text", "input_number", "input_select",
                                       "input_datetime", "date", "time", "datetime", "persistent_notification",
                                       "calendar", "tag", "camera"};
    return domains.contains(domain);
}

QJsonObject simplify(const QJsonObject &s, const RegistryEntry *registry) {
    const QString id = s.value("entity_id").toString();
    const QJsonObject a = s.value("attributes").toObject();
    const QString domain = id.section('.', 0, 0);
    const QString state = clip(s.value("state").toString(), 64);
    const QString kind = kindOf(domain);
    const QString name = a.value("friendly_name").toString();

    QJsonObject o{
        {"id", id},
        {"domain", domain},
        {"name", clip(name.isEmpty() ? id.section('.', 1).replace('_', ' ') : name, 80)},
        {"state", state},
        {"kind", kind},
        // A scene that never ran says "unknown" but works fine.
        {"available", state != "unavailable" && (state != "unknown" || kind == "action")},
    };

    o["technical"] = isTechnicalDomain(domain) || (registry && registry->technical);
    if (registry && !registry->area.isEmpty())
        o["area"] = registry->area;
    if (registry && !registry->device.isEmpty())
        o["device"] = registry->device;
    if (registry && !registry->floor.isEmpty()) {
        o["floor"] = registry->floor;
        o["floorLevel"] = registry->floorLevel;
    }

    bool on = false;
    if (kind == "toggle" || domain == "binary_sensor")
        on = state == "on";
    else if (kind == "climate")
        on = state != "off" && state != "unavailable";
    else if (kind == "cover")
        on = state == "open" || state == "opening";
    else if (kind == "media")
        on = state == "playing";
    else if (kind == "lock")
        on = state == "unlocked" || state == "open";
    else if (domain == "script")
        on = state == "on";
    o["on"] = on;

    const QString unit = a.value("unit_of_measurement").toString();
    if (!unit.isEmpty())
        o["unit"] = clip(unit, 16);
    const QString deviceClass = a.value("device_class").toString();
    if (!deviceClass.isEmpty())
        o["deviceClass"] = clip(deviceClass, 32);

    double v = 0;
    if (domain == "light") {
        // A light that only knows on and off has no brightness to set.
        const QJsonArray modes = a.value("supported_color_modes").toArray();
        bool dimmable = false;
        for (qsizetype i = 0; i < std::min<qsizetype>(modes.size(), 16); ++i)
            if (modes[i].toString() != "onoff")
                dimmable = true;
        if (number(a.value("brightness"), &v)) {
            dimmable = true;
            o["brightness"] = qBound(0, int(std::lround(v / 255.0 * 100.0)), 100);
        } else if (dimmable) {
            o["brightness"] = 0;
        }
        o["dimmable"] = dimmable;
        // Light groups, Hue rooms and zones list their members.
        if (a.value("entity_id").isArray() || a.value("is_hue_group").toBool())
            o["group"] = true;
        if (a.value("entity_id").isArray()) {
            QJsonArray members;
            const QJsonArray ids = a.value("entity_id").toArray();
            for (qsizetype i = 0; i < ids.size() && members.size() < 64; ++i)
                if (isValidId(ids[i].toString()))
                    members.append(ids[i].toString());
            o["members"] = members;
        }
    }
    if (kind == "climate") {
        if (number(a.value("current_temperature"), &v))
            o["current"] = v;
        if (number(a.value("temperature"), &v))
            o["target"] = v;
        o["minTemp"] = number(a.value("min_temp"), &v) ? v : 7.0;
        o["maxTemp"] = number(a.value("max_temp"), &v) ? v : 35.0;
        o["step"] = number(a.value("target_temp_step"), &v) && v > 0 ? v : 0.5;
        const QString action = a.value("hvac_action").toString();
        if (!action.isEmpty())
            o["hvacAction"] = clip(action, 24);
        if (!o.contains("unit"))
            o["unit"] = "°C";
    }
    if (kind == "cover" && number(a.value("current_position"), &v))
        o["position"] = qBound(0, int(std::lround(v)), 100);
    if (kind == "media") {
        const QString title = a.value("media_title").toString();
        if (!title.isEmpty())
            o["title"] = clip(title, 80);
        const QString artist = a.value("media_artist").toString();
        if (!artist.isEmpty())
            o["artist"] = clip(artist, 80);
    }
    if (domain == "weather") {
        if (number(a.value("temperature"), &v))
            o["current"] = v;
        const QString tu = a.value("temperature_unit").toString();
        o["unit"] = tu.isEmpty() ? "°C" : clip(tu, 8);
    }
    return o;
}

QJsonArray simplifyAll(const QJsonArray &states, const Registry &registry, int *total) {
    QJsonArray out;
    int count = 0;
    for (const auto &value : states) {
        const QJsonObject s = value.toObject();
        const QString id = s.value("entity_id").toString();
        if (!isValidId(id))
            continue;
        if (++count > kMaxEntities)
            continue;
        const auto it = registry.constFind(id);
        out.append(simplify(s, it == registry.constEnd() ? nullptr : &it.value()));
    }
    if (total)
        *total = count;
    return out;
}

bool resolve(const QJsonObject &e, const QString &action, const QString &value, ServiceCall *call, QString *error) {
    const QString id = e.value("id").toString();
    const QString domain = e.value("domain").toString();
    const QString kind = e.value("kind").toString();
    const QString state = e.value("state").toString();
    auto fail = [&](const QString &message) {
        if (error)
            *error = message;
        return false;
    };
    if (!isValidId(id))
        return fail("invalid entity id");
    call->domain = domain;
    call->data = QJsonObject{{"entity_id", id}};

    if (action == "toggle") {
        if (kind == "toggle") {
            call->domain = domain == "group" ? "homeassistant" : domain;
            call->service = "toggle";
        } else if (kind == "climate") {
            call->service = state == "off" ? "turn_on" : "turn_off";
        } else if (kind == "cover") {
            call->service = "toggle";
        } else if (kind == "media") {
            call->service = "media_play_pause";
        } else if (kind == "lock") {
            call->service = state == "locked" ? "unlock" : "lock";
        } else if (kind == "action") {
            call->service = domain == "button" || domain == "input_button" ? "press" : "turn_on";
        } else {
            return fail(id + " can only be read");
        }
        return true;
    }
    if (action == "on" || action == "off") {
        if (kind != "toggle" && kind != "climate" && kind != "media")
            return fail(id + " can't be switched " + action);
        call->domain = domain == "group" ? "homeassistant" : domain;
        call->service = action == "on" ? "turn_on" : "turn_off";
        return true;
    }
    if (action == "run" || action == "press") {
        if (kind != "action")
            return fail(id + " isn't a scene, script, or button");
        call->service = domain == "button" || domain == "input_button" ? "press" : "turn_on";
        return true;
    }
    if (action == "brightness") {
        bool ok = false;
        const double pct = value.toDouble(&ok);
        if (domain != "light")
            return fail(id + " isn't a light");
        if (!ok || pct < 0 || pct > 100)
            return fail("brightness is 0 to 100");
        if (pct == 0) {
            call->service = "turn_off";
        } else {
            call->service = "turn_on";
            call->data["brightness_pct"] = int(std::lround(pct));
        }
        return true;
    }
    if (action == "temperature") {
        bool ok = false;
        const double t = value.toDouble(&ok);
        if (kind != "climate")
            return fail(id + " isn't a thermostat");
        if (!ok || !std::isfinite(t))
            return fail("temperature needs a number");
        const double lo = e.value("minTemp").toDouble(7), hi = e.value("maxTemp").toDouble(35);
        call->service = "set_temperature";
        call->data["temperature"] = qBound(lo, t, hi);
        return true;
    }
    if (action == "open" || action == "close" || action == "stop") {
        if (kind != "cover")
            return fail(id + " isn't a cover");
        call->service = action + "_cover";
        return true;
    }
    if (action == "playpause" || action == "next" || action == "previous") {
        if (kind != "media")
            return fail(id + " isn't a media player");
        call->service = action == "playpause" ? "media_play_pause"
                      : action == "next" ? "media_next_track" : "media_previous_track";
        return true;
    }
    if (action == "lock" || action == "unlock") {
        if (kind != "lock")
            return fail(id + " isn't a lock");
        call->service = action;
        return true;
    }
    return fail("unknown action " + action);
}

QJsonArray tilesFor(const QJsonArray &layoutTiles, const QJsonArray &entities) {
    QHash<QString, QJsonObject> byId;
    for (const auto &value : entities) {
        const QJsonObject e = value.toObject();
        byId.insert(e.value("id").toString(), e);
    }
    QJsonArray out;
    for (const auto &value : layoutTiles) {
        const QJsonObject t = value.toObject();
        const QString id = t.value("entity").toString();
        QJsonObject tile = byId.contains(id) ? byId.value(id) : QJsonObject{{"id", id}, {"missing", true}};
        tile["size"] = t.value("size").toString("normal");
        // A room's lights come along, so they can be switched one by one.
        const QJsonArray members = tile.value("members").toArray();
        if (!members.isEmpty()) {
            QJsonArray states;
            for (const auto &m : members)
                if (byId.contains(m.toString()) && m.toString() != id)
                    states.append(byId.value(m.toString()));
            tile["memberStates"] = states;
        }
        out.append(tile);
    }
    return out;
}

namespace {
// Entities worth a tile: switchable or readable things in the house, not
// settings, diagnostics, or something that is gone.
bool usable(const QJsonObject &e) {
    return !e.value("technical").toBool() && e.value("state").toString() != "unavailable";
}

QStringList pick(const QJsonArray &entities, std::function<bool(const QJsonObject &)> match, int limit,
                 QStringList ids = {}) {
    for (const auto &value : entities) {
        const QJsonObject e = value.toObject();
        if (ids.size() >= limit)
            break;
        const QString id = e.value("id").toString();
        if (usable(e) && match(e) && !ids.contains(id))
            ids << id;
    }
    return ids;
}

bool isDomain(const QJsonObject &e, std::initializer_list<const char *> domains) {
    const QString d = e.value("domain").toString();
    for (const char *domain : domains)
        if (d == QLatin1String(domain))
            return true;
    return false;
}

// Areas first, so a room's lights and its thermostat sit together.
QJsonArray byArea(const QJsonArray &entities) {
    QList<QJsonObject> list;
    for (const auto &value : entities)
        list << value.toObject();
    std::stable_sort(list.begin(), list.end(), [](const QJsonObject &a, const QJsonObject &b) {
        return a.value("area").toString().localeAwareCompare(b.value("area").toString()) < 0;
    });
    QJsonArray out;
    for (const auto &e : list)
        out.append(e);
    return out;
}

bool isGroup(const QJsonObject &e) { return e.value("group").toBool(); }
} // namespace

// A room whose lights are all unreachable isn't worth a tile.
QJsonArray withoutDeadGroups(const QJsonArray &all) {
    QSet<QString> unavailable;
    for (const auto &value : all)
        if (value.toObject().value("state").toString() == "unavailable")
            unavailable.insert(value.toObject().value("id").toString());
    QJsonArray out;
    for (const auto &value : all) {
        const QJsonArray members = value.toObject().value("members").toArray();
        bool dead = !members.isEmpty();
        for (const auto &m : members)
            dead = dead && unavailable.contains(m.toString());
        if (!dead)
            out.append(value);
    }
    return out;
}

QStringList suggestedPopup(const QJsonArray &all) {
    const QJsonArray entities = byArea(withoutDeadGroups(all));
    // Rooms rather than single bulbs, then the thermostats.
    QStringList ids = pick(entities, [](const QJsonObject &e) { return isDomain(e, {"light"}) && isGroup(e); }, 8);
    ids = pick(entities, [](const QJsonObject &e) { return isDomain(e, {"climate"}); }, 8, ids);
    if (ids.size() < 4)
        ids = pick(entities, [](const QJsonObject &e) { return isDomain(e, {"light", "switch"}); }, 6, ids);
    return ids;
}

QStringList suggestedWindow(const QJsonArray &all) {
    const QJsonArray entities = byArea(withoutDeadGroups(all));
    const int limit = 40;
    QStringList ids = pick(entities, [](const QJsonObject &e) { return isDomain(e, {"light"}) && isGroup(e); }, limit);
    ids = pick(entities, [](const QJsonObject &e) { return isDomain(e, {"climate", "water_heater"}); }, limit, ids);
    ids = pick(entities, [](const QJsonObject &e) { return isDomain(e, {"scene", "script", "input_button"}); }, limit, ids);
    ids = pick(entities, [](const QJsonObject &e) { return isDomain(e, {"cover", "media_player", "lock", "fan"}); }, limit, ids);
    // Single lights only when no room already switches them.
    QSet<QString> inGroups;
    for (const auto &value : entities)
        for (const auto &m : value.toObject().value("members").toArray())
            inGroups.insert(m.toString());
    ids = pick(entities, [&](const QJsonObject &e) {
        return isDomain(e, {"light"}) && !isGroup(e) && !inGroups.contains(e.value("id").toString());
    }, limit, ids);
    ids = pick(entities, [](const QJsonObject &e) { return isDomain(e, {"switch", "input_boolean"}); }, limit, ids);
    return ids;
}

} // namespace Entity
