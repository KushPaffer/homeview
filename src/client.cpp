#include "client.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QPointer>
#include <QUrl>
#include <memory>

namespace {
constexpr int kTimeoutMs = 8000;

QString describe(QNetworkReply *reply) {
    switch (reply->error()) {
    case QNetworkReply::ConnectionRefusedError: return QObject::tr("Connection refused");
    case QNetworkReply::HostNotFoundError: return QObject::tr("Host not found");
    case QNetworkReply::OperationCanceledError:
    case QNetworkReply::TimeoutError: return QObject::tr("No answer");
    case QNetworkReply::SslHandshakeFailedError: return QObject::tr("The certificate isn't trusted");
    default: return reply->errorString();
    }
}
} // namespace

Client::Client(QObject *parent) : QObject(parent) {
    m_network.setTransferTimeout(kTimeoutMs);
}

QNetworkRequest Client::request(const QString &path) const {
    QNetworkRequest r(QUrl(m_config.url + path));
    r.setRawHeader("Authorization", "Bearer " + m_config.token.toUtf8());
    r.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    // The token goes with every request, so a redirect may only stay on the
    // same scheme, host, and port; anything else ends as an error.
    r.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
    r.setTransferTimeout(kTimeoutMs);
    return r;
}

void Client::get(const QString &path, qint64 limit,
                 std::function<void(int, const QByteArray &, const QString &)> done) {
    QNetworkReply *reply = m_network.get(request(path));
    // Never holds more than the limit: the buffer stops there, and the reply
    // is aborted as soon as more arrives or is announced.
    reply->setReadBufferSize(limit + 1);
    auto tooLarge = std::make_shared<bool>(false);
    connect(reply, &QNetworkReply::downloadProgress, reply, [reply, limit, tooLarge](qint64 received, qint64 total) {
        if (received >= limit || total >= limit) {
            *tooLarge = true;
            reply->abort();
        }
    });
    connect(reply, &QNetworkReply::finished, this, [reply, limit, done, tooLarge] {
        reply->deleteLater();
        // A full buffer holds the transfer back until it times out, so a
        // reply that ends there is too large, whatever else it says.
        if (*tooLarge || reply->bytesAvailable() >= limit)
            return done(0, {}, QObject::tr("Home Assistant's answer is too large"));
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->read(limit);
        if (status == 401 || status == 403)
            return done(status, {}, QObject::tr("The access token was rejected"));
        // A transfer cut short (timeout, dropped connection) is an error even
        // after a 200 header.
        if (reply->error() != QNetworkReply::NoError && (status == 0 || status == 200))
            return done(0, {}, describe(reply));
        if (status != 200)
            return done(status, {}, QObject::tr("Home Assistant answered %1").arg(status));
        done(status, body, {});
    });
}

void Client::fetch(std::function<void(const Snapshot &)> done) {
    Snapshot base;
    base.configured = m_config.isComplete();
    if (!base.configured) {
        base.errorCode = "setup";
        base.error = tr("Not set up");
        return done(base);
    }
    QPointer<Client> self(this);
    auto readStates = [self, done](Snapshot s) {
        if (!self)
            return;
        self->get("/api/states", kMaxStates, [self, done, s](int status, const QByteArray &body, const QString &error) mutable {
            s.fetchedAt = QDateTime::currentMSecsSinceEpoch();
            if (!error.isEmpty()) {
                s.errorCode = status == 401 || status == 403 ? "auth" : status == 0 ? "unreachable" : "http";
                s.error = error;
                return done(s);
            }
            const QJsonDocument doc = QJsonDocument::fromJson(body);
            if (!doc.isArray()) {
                s.errorCode = "invalid";
                s.error = QObject::tr("Home Assistant sent something unexpected");
                return done(s);
            }
            s.online = true;
            if (!self)
                return done(s);
            s.locationName = self->m_locationName;
            s.version = self->m_version;
            const QJsonArray states = doc.array();
            self->withRegistry(states, [self, done, s, states]() mutable {
                s.entities = Entity::simplifyAll(states, self ? self->m_registry : Registry(), &s.entitiesTotal);
                done(s);
            });
        });
    };
    if (!m_locationName.isEmpty() || !m_version.isEmpty())
        return readStates(base);
    // The instance's name and version, once per run.
    get("/api/config", 1024 * 1024, [self, base, readStates, epoch = m_epoch](int, const QByteArray &body, const QString &) {
        if (self && self->m_epoch == epoch) {
            const QJsonObject o = QJsonDocument::fromJson(body).object();
            self->m_locationName = o.value("location_name").toString().simplified().left(64);
            self->m_version = o.value("version").toString().simplified().left(32);
        }
        readStates(base);
    });
}

// The registry rarely changes, so it is read at most every ten minutes, or
// sooner when an entity shows up that it doesn't know yet. When it can't be
// read the tiles still work, just without areas and with every entity offered.
void Client::withRegistry(const QJsonArray &states, std::function<void()> next) {
    if (m_registryUrl != m_config.url) {
        m_registry = m_cacheDirectory.isEmpty() ? Registry()
                   : RegistryCache::load(m_cacheDirectory, m_config.url, &m_registryAt);
        m_registryUrl = m_config.url;
    }
    bool unknown = false;
    for (const auto &value : states) {
        const QString id = value.toObject().value("entity_id").toString();
        if (!m_registry.contains(id)) {
            unknown = true;
            break;
        }
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const bool stale = now - m_registryAt > 10 * 60 * 1000;
    // An unknown entity only forces a new read once a minute, since some
    // entities (from YAML, without a unique id) never are in the registry.
    if (!stale && !(unknown && now - m_registryAt > 60 * 1000))
        return next();
    QPointer<Client> self(this);
    RegistryFetch::run(m_config, this, [self, next, now, epoch = m_epoch](const Registry &registry, const QString &error) {
        if (self && self->m_epoch == epoch) {
            self->m_registryAt = now;
            if (error.isEmpty()) {
                self->m_registry = registry;
                if (!self->m_cacheDirectory.isEmpty())
                    RegistryCache::save(self->m_cacheDirectory, self->m_config.url, registry, now);
            }
        }
        next();
    });
}

void Client::fetchEntity(const QString &id, std::function<void(const QJsonObject &, const QString &)> done) {
    if (!m_config.isComplete())
        return done({}, tr("Not set up"));
    if (!Entity::isValidId(id))
        return done({}, tr("%1 isn't an entity id").arg(id));
    get("/api/states/" + id, 4 * 1024 * 1024, [id, done](int status, const QByteArray &body, const QString &error) {
        if (status == 404)
            return done({}, QObject::tr("Home Assistant has no %1").arg(id));
        if (!error.isEmpty())
            return done({}, error);
        const QJsonObject state = QJsonDocument::fromJson(body).object();
        if (state.value("entity_id").toString() != id)
            return done({}, QObject::tr("Home Assistant sent something unexpected"));
        done(Entity::simplify(state), {});
    });
}

void Client::call(const Entity::ServiceCall &call, std::function<void(const QString &)> done) {
    if (!m_config.isComplete())
        return done(tr("Not set up"));
    QNetworkReply *reply = m_network.post(request("/api/services/" + call.domain + "/" + call.service),
                                          QJsonDocument(call.data).toJson(QJsonDocument::Compact));
    // Only an error message is ever read from the answer, so 64 KiB is plenty;
    // a larger answer is cut off rather than buffered.
    constexpr qint64 kMaxAnswer = 65536;
    reply->setReadBufferSize(kMaxAnswer);
    connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 received, qint64) {
        if (received > kMaxAnswer)
            reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [reply, done] {
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 401 || status == 403)
            return done(QObject::tr("The access token was rejected"));
        if (status == 0)
            return done(describe(reply));
        if (status < 200 || status >= 300) {
            const QString message = QJsonDocument::fromJson(reply->read(kMaxAnswer)).object().value("message").toString();
            return done(message.isEmpty() ? QObject::tr("Home Assistant answered %1").arg(status)
                                          : message.simplified().left(200));
        }
        done({});
    });
}
