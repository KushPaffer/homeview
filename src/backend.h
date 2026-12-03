#pragma once

#include <QFileSystemWatcher>
#include <QHash>
#include <QSet>
#include <QJsonArray>
#include <QObject>
#include <QTimer>
#include <QVariantList>

#include "client.h"
#include "layout.h"

// The window's state: the latest states from Home Assistant, both views'
// tiles, and the connection settings.
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool configured READ configured NOTIFY configChanged)
    Q_PROPERTY(QString url READ url NOTIFY configChanged)
    Q_PROPERTY(bool hasToken READ hasToken NOTIFY configChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(bool online READ online NOTIFY updated)
    Q_PROPERTY(bool hasData READ hasData NOTIFY updated)
    Q_PROPERTY(QString errorCode READ errorCode NOTIFY updated)
    Q_PROPERTY(QString error READ error NOTIFY updated)
    Q_PROPERTY(QString locationName READ locationName NOTIFY updated)
    Q_PROPERTY(QString version READ version NOTIFY updated)
    Q_PROPERTY(QVariantList entities READ entities NOTIFY updated)
    Q_PROPERTY(QVariantList windowTiles READ windowTiles NOTIFY tilesChanged)
    Q_PROPERTY(QVariantList popupTiles READ popupTiles NOTIFY tilesChanged)
    Q_PROPERTY(QString actionError READ actionError NOTIFY actionErrorChanged)
    // Every home HomeView knows (id, name, url, host, current) and the one shown.
    Q_PROPERTY(QVariantList homes READ homes NOTIFY homesChanged)
    Q_PROPERTY(QString homeId READ homeId NOTIFY homesChanged)

public:
    // The base directory holds homes.json and one directory per home.
    explicit Backend(const QString &baseDirectory, QObject *parent = nullptr);

    bool configured() const { return m_client.config().isComplete(); }
    QString url() const { return m_client.config().url; }
    bool hasToken() const { return !m_client.config().token.isEmpty(); }
    bool loading() const { return m_fetching; }
    bool online() const { return m_snapshot.online; }
    bool hasData() const { return m_snapshot.fetchedAt > 0; }
    QString errorCode() const { return m_snapshot.errorCode; }
    QString error() const { return m_snapshot.error; }
    QString locationName() const { return m_snapshot.locationName; }
    QString version() const { return m_snapshot.version; }
    QVariantList entities() const { return m_entities; }
    QVariantList windowTiles() const { return m_windowTiles; }
    QVariantList popupTiles() const { return m_popupTiles; }
    QString actionError() const { return m_actionError; }
    QVariantList homes() const { return m_homes; }
    QString homeId() const { return m_homeId; }

    Q_INVOKABLE void refresh();
    // Runs a tile's action, see Entity::resolve.
    Q_INVOKABLE void call(const QString &id, const QString &action, const QString &value = {});
    Q_INVOKABLE void addTile(const QString &view, const QString &id, int index = -1);
    Q_INVOKABLE void removeTile(const QString &view, const QString &id);
    Q_INVOKABLE void moveTile(const QString &view, const QString &id, int index);
    Q_INVOKABLE void setTileSize(const QString &view, const QString &id, const QString &size);
    // Saves the connection; an empty token keeps the stored one. Returns an
    // error message, or an empty string.
    Q_INVOKABLE QString save(const QString &url, const QString &token);
    Q_INVOKABLE void openInBrowser();
    // Shows another home; the bar follows, since both read the current one.
    Q_INVOKABLE void switchHome(const QString &id);
    // Adds an empty home and shows it, so its connection can be entered.
    // Returns an error message, or an empty string.
    Q_INVOKABLE QString addHome();
    // Forgets a home with its connection and tiles.
    Q_INVOKABLE QString removeHome(const QString &id);
    // The user's own name for a home; empty uses Home Assistant's.
    Q_INVOKABLE QString renameHome(const QString &id, const QString &label);

signals:
    void updated();
    void loadingChanged();
    void configChanged();
    void tilesChanged();
    void actionErrorChanged();
    void homesChanged();

private:
    void rebuildTiles();
    void watchLayout();
    void changeLayout(const std::function<bool(Layout &)> &change);
    void setActionError(const QString &error);
    // Points everything at the given home and asks it for its states.
    void showHome(const QString &id);
    void reloadHomes();

    // Switched a moment ago and not yet reported back: Home Assistant
    // (a Hue room especially) can take seconds, and its answers meanwhile
    // still say the old state. The tiles show the new one, marked pending,
    // until it is confirmed or 12 seconds pass.
    // from: what Home Assistant said when it was clicked. If that already
    // was the wanted state (a quick click back), an earlier call may still
    // flip it, so only a later report or 6 seconds confirm it.
    struct Pending { bool on; bool from; qint64 since; };
    QHash<QString, Pending> m_pending;
    QJsonArray withPending(const QJsonArray &entities) const;
    void prunePending();
    // One call per entity at a time, so a later click can't overtake an
    // earlier one on the way; clicks meanwhile leave only the last to send.
    QSet<QString> m_sending;
    QHash<QString, Entity::ServiceCall> m_queued;
    void send(const QString &id, const Entity::ServiceCall &call);

    QString m_base;
    QString m_homeId;
    QVariantList m_homes;
    // Bumped on every switch, so an answer from the home shown before is
    // dropped instead of filling the new one's tiles.
    int m_generation = 0;
    QString m_directory;
    Client m_client;
    Snapshot m_snapshot;
    Layout m_layout;
    bool m_fetching = false;
    bool m_refetch = false;
    QTimer m_timer;
    QTimer m_errorTimer;
    QFileSystemWatcher m_watcher;
    QTimer m_layoutDebounce;
    QVariantList m_entities, m_windowTiles, m_popupTiles;
    QString m_actionError;
};
