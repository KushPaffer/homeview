#include "backend.h"

#include <QDesktopServices>
#include <QFileInfo>
#include <QPointer>
#include <QUrl>
#include <algorithm>

Backend::Backend(const QString &configDirectory, QObject *parent)
    : QObject(parent), m_directory(configDirectory) {
    m_client.setConfig(Config::load(m_directory));
    m_client.setCacheDirectory(m_directory);
    m_layout = Layout::load(m_directory);

    m_timer.setInterval(3000);
    connect(&m_timer, &QTimer::timeout, this, &Backend::refresh);
    m_timer.start();

    m_errorTimer.setSingleShot(true);
    m_errorTimer.setInterval(6000);
    connect(&m_errorTimer, &QTimer::timeout, this, [this] { setActionError({}); });

    // The bar widget changes the layout through the CLI, so the window
    // follows the file rather than keeping its own copy.
    m_layoutDebounce.setSingleShot(true);
    m_layoutDebounce.setInterval(60);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_layoutDebounce.start(); });
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { m_layoutDebounce.start(); });
    connect(&m_layoutDebounce, &QTimer::timeout, this, [this] {
        watchLayout();
        m_layout = Layout::load(m_directory);
        rebuildTiles();
    });
    watchLayout();
    refresh();
}

void Backend::watchLayout() {
    const auto paths = m_watcher.files() + m_watcher.directories();
    if (!paths.isEmpty())
        m_watcher.removePaths(paths);
    if (QFileInfo::exists(m_directory))
        m_watcher.addPath(m_directory);
    if (QFileInfo::exists(m_directory + "/layout.json"))
        m_watcher.addPath(m_directory + "/layout.json");
}

void Backend::refresh() {
    // One request at a time; a refresh asked for meanwhile runs right after,
    // so a switched light shows its new state without waiting for the timer.
    if (m_fetching) {
        m_refetch = true;
        return;
    }
    m_fetching = true;
    emit loadingChanged();
    QPointer<Backend> self(this);
    m_client.fetch([self](const Snapshot &s) {
        if (!self)
            return;
        self->m_fetching = false;
        const bool wasOnline = self->m_snapshot.online;
        self->m_snapshot = s;
        // The first answer lays out a few tiles to start with.
        if (s.online && !Layout::exists(self->m_directory)) {
            self->m_layout.setIds("popup", Entity::suggestedPopup(s.entities));
            self->m_layout.setIds("window", Entity::suggestedWindow(s.entities));
            self->m_layout.save(self->m_directory, nullptr);
            self->watchLayout();
        }
        QVariantList list = QJsonArray(s.entities).toVariantList();
        // By area, then name, so the picker shows a room's things together.
        std::sort(list.begin(), list.end(), [](const QVariant &a, const QVariant &b) {
            const QVariantMap x = a.toMap(), y = b.toMap();
            const QString xa = x.value("area").toString(), ya = y.value("area").toString();
            if (xa != ya)
                return xa.isEmpty() != ya.isEmpty() ? !xa.isEmpty() : xa.localeAwareCompare(ya) < 0;
            return x.value("name").toString().localeAwareCompare(y.value("name").toString()) < 0;
        });
        // Offline answers always go out, since the error may have changed.
        const bool changed = list != self->m_entities || !s.online || !wasOnline;
        self->m_entities = list;
        self->rebuildTiles();
        if (changed)
            emit self->updated();
        emit self->loadingChanged();
        if (self->m_refetch) {
            self->m_refetch = false;
            self->refresh();
        }
    });
}

void Backend::rebuildTiles() {
    const QVariantList window = Entity::tilesFor(m_layout.tiles("window"), m_snapshot.entities).toVariantList();
    const QVariantList popup = Entity::tilesFor(m_layout.tiles("popup"), m_snapshot.entities).toVariantList();
    // Most refreshes change nothing; only real changes reach the tiles.
    if (window == m_windowTiles && popup == m_popupTiles)
        return;
    m_windowTiles = window;
    m_popupTiles = popup;
    emit tilesChanged();
}

void Backend::setActionError(const QString &error) {
    if (error == m_actionError)
        return;
    m_actionError = error;
    if (!error.isEmpty())
        m_errorTimer.start();
    emit actionErrorChanged();
}

void Backend::call(const QString &id, const QString &action, const QString &value) {
    QJsonObject entity;
    for (const auto &e : m_snapshot.entities)
        if (e.toObject().value("id").toString() == id)
            entity = e.toObject();
    Entity::ServiceCall serviceCall;
    QString error;
    if (!Entity::resolve(entity, action, value, &serviceCall, &error))
        return setActionError(error);
    QPointer<Backend> self(this);
    m_client.call(serviceCall, [self](const QString &error) {
        if (!self)
            return;
        self->setActionError(error);
        self->refresh();
    });
}

void Backend::changeLayout(const std::function<bool(Layout &)> &change) {
    // Re-read first, so a change the bar made a moment ago isn't lost.
    m_layout = Layout::load(m_directory);
    if (!change(m_layout) && Layout::exists(m_directory))
        return;
    QString error;
    if (!m_layout.save(m_directory, &error))
        setActionError(error);
    watchLayout();
    rebuildTiles();
}

void Backend::addTile(const QString &view, const QString &id, int index) {
    changeLayout([&](Layout &l) { return l.add(view, id, index); });
}

void Backend::removeTile(const QString &view, const QString &id) {
    changeLayout([&](Layout &l) { return l.remove(view, id); });
}

void Backend::moveTile(const QString &view, const QString &id, int index) {
    changeLayout([&](Layout &l) { return l.move(view, id, index); });
}

void Backend::setTileSize(const QString &view, const QString &id, const QString &size) {
    changeLayout([&](Layout &l) { return l.setSize(view, id, size); });
}

QString Backend::save(const QString &url, const QString &token) {
    Config c = m_client.config();
    c.url = Config::normalizeUrl(url);
    if (!token.trimmed().isEmpty())
        c.token = token.trimmed();
    if (c.url.isEmpty())
        return tr("Enter Home Assistant's address, such as http://homeassistant.local:8123.");
    if (c.token.isEmpty())
        return tr("Paste a long-lived access token.");
    QString error;
    if (!c.save(m_directory, &error))
        return error;
    m_client.setConfig(c);
    m_snapshot = Snapshot();
    emit configChanged();
    emit updated();
    refresh();
    return {};
}

void Backend::openInBrowser() {
    if (!url().isEmpty())
        QDesktopServices::openUrl(QUrl(url()));
}
