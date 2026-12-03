#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <functional>

#include "config.h"
#include "entity.h"
#include "registry.h"

// What HomeView last read from Home Assistant.
struct Snapshot {
    bool configured = false;
    bool online = false;
    // "", "setup", "auth", "unreachable", "http", "invalid"
    QString errorCode;
    QString error;
    QString locationName;
    QString version;
    QJsonArray entities;  // simplified, see Entity::simplify; at most Entity::kMaxEntities
    int entitiesTotal = 0;  // valid entities Home Assistant listed
    qint64 fetchedAt = 0;
};

// Talks to Home Assistant's REST API with a long-lived access token.
// The answer to /api/states is capped, so a broken proxy can't fill memory.
class Client : public QObject {
    Q_OBJECT

public:
    explicit Client(QObject *parent = nullptr);

    // A new address or token reads the instance name and version again.
    void setConfig(const Config &config) {
        m_config = config;
        m_locationName.clear();
        m_version.clear();
        ++m_epoch;
    }
    const Config &config() const { return m_config; }
    // Where the registry cache lives; without one it is fetched every time.
    void setCacheDirectory(const QString &directory) {
        m_cacheDirectory = directory;
        m_registryUrl.clear();  // read again from the new place
        m_registryAt = 0;
        ++m_epoch;
    }

    // Reads every state (and, once, the instance name and version).
    void fetch(std::function<void(const Snapshot &)> done);
    // Reads one entity, simplified; done gets it or an error.
    void fetchEntity(const QString &id, std::function<void(const QJsonObject &, const QString &)> done);
    // Calls a service; done gets an empty string or the error.
    void call(const Entity::ServiceCall &call, std::function<void(const QString &)> done);

    static constexpr qint64 kMaxStates = 32 * 1024 * 1024;

private:
    void withRegistry(const QJsonArray &states, std::function<void()> next);
    QNetworkRequest request(const QString &path) const;
    void get(const QString &path, qint64 limit, std::function<void(int status, const QByteArray &body, const QString &error)> done);

    Config m_config;
    QNetworkAccessManager m_network;
    QString m_locationName, m_version;
    QString m_cacheDirectory;
    Registry m_registry;
    qint64 m_registryAt = 0;
    QString m_registryUrl;
    // Changes with the connection, so an answer still on its way from the
    // previous one (another home) never lands in this one's name or cache.
    int m_epoch = 0;
};
