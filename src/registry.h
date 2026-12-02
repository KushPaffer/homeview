#pragma once

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QSet>
#include <functional>

#include "config.h"

// What Home Assistant knows about each entity beyond its state: the floor
// and area it is in, the device it belongs to, and whether it is a technical entity
// (configuration, diagnostics, or hidden), which dashboards leave out.
// Only the WebSocket API has this, so it is read there and cached in
// registry.json beside the config, for the bar's short-lived commands.
struct RegistryEntry {
    QString area;
    QString floor;
    int floorLevel = 1000;  // no floor sorts last
    QString device;
    bool technical = false;
};

using Registry = QHash<QString, RegistryEntry>;

namespace RegistryCache {

// Builds the table from the registry lists Home Assistant sends.
Registry build(const QJsonArray &entities, const QJsonArray &devices, const QJsonArray &areas,
               const QJsonArray &floors = {});

QJsonObject toJson(const Registry &registry, qint64 fetchedAt);
Registry fromJson(const QJsonObject &o, qint64 *fetchedAt);

// Reads the cache; empty when there is none or it is for another server.
Registry load(const QString &directory, const QString &url, qint64 *fetchedAt);
void save(const QString &directory, const QString &url, const Registry &registry, qint64 fetchedAt);

} // namespace RegistryCache

// One WebSocket session: sign in, ask for the entity, device, and area
// registries, close. Answers are capped like the REST ones.
class RegistryFetch : public QObject {
    Q_OBJECT

public:
    static void run(const Config &config, QObject *context,
                    std::function<void(const Registry &, const QString &error)> done);
};
