#include "registry.h"

#include <algorithm>

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPointer>
#include <QSaveFile>
#include <QTimer>
#include <QUrl>
#include <QWebSocket>
#include <memory>

namespace {
constexpr qint64 kMaxMessage = 32 * 1024 * 1024;
constexpr qsizetype kMaxRegistryEntities = 20000;  // disabled ones count too
constexpr qsizetype kMaxDevices = 5000;
constexpr qsizetype kMaxAreas = 500;
constexpr qsizetype kMaxFloors = 100;
constexpr int kTimeoutMs = 10000;

QString clip(const QString &text, int length) {
    const QString t = text.simplified();
    return t.size() > length ? t.left(length - 1) + QStringLiteral("…") : t;
}
} // namespace

namespace RegistryCache {

Registry build(const QJsonArray &entities, const QJsonArray &devices, const QJsonArray &areas,
               const QJsonArray &floors) {
    // Each list is read only up to its limit, so a huge registry is never
    // held whole: far above a real home, far below what could hurt.
    const auto first = [](const QJsonArray &list, qsizetype limit) { return std::min(list.size(), limit); };
    struct Floor { QString name; int level = 1000; };
    QHash<QString, Floor> floorInfo;
    for (qsizetype i = 0; i < first(floors, kMaxFloors); ++i) {
        const QJsonObject f = floors[i].toObject();
        const QJsonValue level = f.value("level");
        floorInfo.insert(f.value("floor_id").toString(),
                         {clip(f.value("name").toString(), 48), level.isDouble() ? level.toInt() : 999});
    }
    QHash<QString, QString> areaNames;
    QHash<QString, Floor> areaFloors;
    for (qsizetype i = 0; i < first(areas, kMaxAreas); ++i) {
        const QJsonObject a = areas[i].toObject();
        areaNames.insert(a.value("area_id").toString(), clip(a.value("name").toString(), 48));
        const QString floorId = a.value("floor_id").toString();
        if (floorInfo.contains(floorId))
            areaFloors.insert(a.value("area_id").toString(), floorInfo.value(floorId));
    }
    // A bridge's own switches (permit join, restart) and service devices
    // (Backup) are plumbing, not things in the house; the weather isn't.
    struct Device { QString name, area; bool plumbing = false; };
    QHash<QString, Device> deviceInfo;
    for (qsizetype i = 0; i < first(devices, kMaxDevices); ++i) {
        const QJsonObject d = devices[i].toObject();
        const QString byUser = d.value("name_by_user").toString();
        deviceInfo.insert(d.value("id").toString(),
                          {clip(byUser.isEmpty() ? d.value("name").toString() : byUser, 64),
                           d.value("area_id").toString(),
                           // Hue rooms are service devices too, but in an area.
                           (d.value("entry_type").toString() == "service" && d.value("area_id").toString().isEmpty())
                               || d.value("manufacturer").toString() == "Zigbee2MQTT"
                               || d.value("model").toString() == "Bridge"});
    }
    Registry registry;
    for (qsizetype i = 0; i < first(entities, kMaxRegistryEntities); ++i) {
        const QJsonObject e = entities[i].toObject();
        const QString id = e.value("entity_id").toString();
        if (id.isEmpty() || id.size() > 255)
            continue;
        const Device device = deviceInfo.value(e.value("device_id").toString());
        // An entity's own area wins over its device's.
        const QString areaId = e.value("area_id").toString().isEmpty() ? device.area : e.value("area_id").toString();
        RegistryEntry entry;
        entry.area = areaNames.value(areaId);
        if (areaFloors.contains(areaId)) {
            entry.floor = areaFloors.value(areaId).name;
            entry.floorLevel = areaFloors.value(areaId).level;
        }
        entry.device = device.name;
        entry.technical = !e.value("entity_category").isNull() && !e.value("entity_category").toString().isEmpty();
        entry.technical = entry.technical || !e.value("hidden_by").toString().isEmpty()
                          || !e.value("disabled_by").toString().isEmpty()
                          || (device.plumbing && !id.startsWith("weather."));
        registry.insert(id, entry);
    }
    return registry;
}

QJsonObject toJson(const Registry &registry, qint64 fetchedAt) {
    QJsonObject entities;
    for (auto it = registry.begin(); it != registry.end(); ++it)
        entities.insert(it.key(), QJsonObject{{"area", it->area}, {"device", it->device}, {"technical", it->technical},
                                              {"floor", it->floor}, {"floorLevel", it->floorLevel}});
    return QJsonObject{{"fetchedAt", fetchedAt}, {"entities", entities}};
}

Registry fromJson(const QJsonObject &o, qint64 *fetchedAt) {
    Registry registry;
    const QJsonObject entities = o.value("entities").toObject();
    for (auto it = entities.begin(); it != entities.end() && registry.size() < kMaxRegistryEntities; ++it) {
        const QJsonObject e = it.value().toObject();
        RegistryEntry entry;
        entry.area = clip(e.value("area").toString(), 48);
        entry.floor = clip(e.value("floor").toString(), 48);
        entry.floorLevel = e.value("floorLevel").toInt(1000);
        entry.device = clip(e.value("device").toString(), 64);
        entry.technical = e.value("technical").toBool();
        registry.insert(it.key(), entry);
    }
    if (fetchedAt)
        *fetchedAt = qint64(o.value("fetchedAt").toDouble());
    return registry;
}

Registry load(const QString &directory, const QString &url, qint64 *fetchedAt) {
    if (fetchedAt)
        *fetchedAt = 0;
    QFile file(directory + "/registry.json");
    if (!QFileInfo(file).isFile() || !file.open(QIODevice::ReadOnly) || file.size() > kMaxMessage)
        return {};
    const QJsonObject o = QJsonDocument::fromJson(file.read(kMaxMessage)).object();
    if (o.value("url").toString() != url)
        return {};
    return fromJson(o, fetchedAt);
}

void save(const QString &directory, const QString &url, const Registry &registry, qint64 fetchedAt) {
    QJsonObject o = toJson(registry, fetchedAt);
    o["url"] = url;
    QSaveFile file(directory + "/registry.json");
    if (file.open(QIODevice::WriteOnly) && file.write(QJsonDocument(o).toJson(QJsonDocument::Compact)) >= 0)
        file.commit();
}

} // namespace RegistryCache

void RegistryFetch::run(const Config &config, QObject *context,
                        std::function<void(const Registry &, const QString &)> done) {
    QUrl url(config.url);
    url.setScheme(url.scheme() == "https" ? "wss" : "ws");
    url.setPath("/api/websocket");

    auto *socket = new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, context);
    socket->setMaxAllowedIncomingMessageSize(kMaxMessage);
    socket->setMaxAllowedIncomingFrameSize(kMaxMessage);
    auto *timeout = new QTimer(socket);
    timeout->setSingleShot(true);

    struct State {
        QJsonArray entities, devices, areas, floors;
        int answers = 0;
        bool finished = false;
    };
    auto state = std::make_shared<State>();
    auto finish = [socket, state, done](const Registry &registry, const QString &error) {
        if (state->finished)
            return;
        state->finished = true;
        socket->abort();
        socket->deleteLater();
        done(registry, error);
    };

    QObject::connect(timeout, &QTimer::timeout, socket, [finish] { finish({}, QObject::tr("No answer")); });
    QObject::connect(socket, &QWebSocket::errorOccurred, socket, [socket, finish](QAbstractSocket::SocketError) {
        finish({}, socket->errorString());
    });
    QObject::connect(socket, &QWebSocket::disconnected, socket, [finish] {
        finish({}, QObject::tr("Home Assistant closed the connection"));
    });
    QObject::connect(socket, &QWebSocket::textMessageReceived, socket,
                     [socket, state, finish, token = config.token](const QString &message) {
        const QJsonObject m = QJsonDocument::fromJson(message.toUtf8()).object();
        const QString type = m.value("type").toString();
        if (type == "auth_required") {
            socket->sendTextMessage(QJsonDocument(QJsonObject{{"type", "auth"}, {"access_token", token}})
                                        .toJson(QJsonDocument::Compact));
        } else if (type == "auth_invalid") {
            finish({}, QObject::tr("The access token was rejected"));
        } else if (type == "auth_ok") {
            const char *commands[] = {"config/entity_registry/list", "config/device_registry/list",
                                      "config/area_registry/list", "config/floor_registry/list"};
            for (int i = 0; i < 4; ++i)
                socket->sendTextMessage(QJsonDocument(QJsonObject{{"id", i + 1}, {"type", commands[i]}})
                                            .toJson(QJsonDocument::Compact));
        } else if (type == "result") {
            const int id = m.value("id").toInt();
            // Floors came in Home Assistant 2024.4; without them areas just
            // have no floor.
            if (!m.value("success").toBool() && id != 4)
                return finish({}, m.value("error").toObject().value("message").toString().left(200));
            const QJsonArray result = m.value("result").toArray();
            if (id == 1) state->entities = result;
            else if (id == 2) state->devices = result;
            else if (id == 3) state->areas = result;
            else if (id == 4) state->floors = result;
            if (++state->answers == 4)
                finish(RegistryCache::build(state->entities, state->devices, state->areas, state->floors), {});
        }
    });

    timeout->start(kTimeoutMs);
    socket->open(url);
}
