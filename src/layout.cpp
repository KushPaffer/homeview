#include "layout.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>

#include "entity.h"

namespace {
constexpr int kMaxTiles = 200;

// Keeps only well-formed, distinct tiles, so a hand-edited file can't put
// anything odd in front of the bar.
QJsonArray clean(const QJsonArray &raw) {
    QJsonArray out;
    QSet<QString> seen;
    for (const auto &value : raw) {
        const QJsonObject t = value.toObject();
        const QString id = t.value("entity").toString();
        if (!Entity::isValidId(id) || seen.contains(id) || out.size() >= kMaxTiles)
            continue;
        seen.insert(id);
        QJsonObject tile{{"entity", id}};
        if (t.value("size").toString() == "wide")
            tile["size"] = "wide";
        out.append(tile);
    }
    return out;
}
} // namespace

bool Layout::exists(const QString &directory) {
    return QFile::exists(directory + "/layout.json");
}

Layout Layout::load(const QString &directory) {
    Layout layout;
    QFile file(directory + "/layout.json");
    if (!QFileInfo(file).isFile() || !file.open(QIODevice::ReadOnly) || file.size() > 1048576)
        return layout;
    const QJsonObject o = QJsonDocument::fromJson(file.read(1048576)).object();
    layout.m_popup = clean(o.value("popup").toArray());
    layout.m_window = clean(o.value("window").toArray());
    return layout;
}

bool Layout::save(const QString &directory, QString *error) const {
    if (!QDir().mkpath(directory)) {
        if (error)
            *error = QObject::tr("Could not create %1").arg(directory);
        return false;
    }
    QSaveFile file(directory + "/layout.json");
    const QJsonObject o{{"popup", m_popup}, {"window", m_window}};
    if (!file.open(QIODevice::WriteOnly) || file.write(QJsonDocument(o).toJson()) < 0 || !file.commit()) {
        if (error)
            *error = QObject::tr("Could not write %1").arg(file.fileName());
        return false;
    }
    return true;
}

QJsonArray Layout::tiles(const QString &view) const { return list(view); }

QStringList Layout::ids(const QString &view) const {
    QStringList out;
    for (const auto &t : list(view))
        out << t.toObject().value("entity").toString();
    return out;
}

int Layout::indexOf(const QString &view, const QString &id) const {
    const QJsonArray &l = list(view);
    for (int i = 0; i < l.size(); ++i)
        if (l[i].toObject().value("entity").toString() == id)
            return i;
    return -1;
}

bool Layout::add(const QString &view, const QString &id, int index) {
    if (!isView(view) || !Entity::isValidId(id) || indexOf(view, id) >= 0 || list(view).size() >= kMaxTiles)
        return false;
    QJsonArray &l = list(view);
    if (index < 0 || index > l.size())
        index = l.size();
    l.insert(index, QJsonObject{{"entity", id}});
    return true;
}

bool Layout::remove(const QString &view, const QString &id) {
    const int i = isView(view) ? indexOf(view, id) : -1;
    if (i < 0)
        return false;
    list(view).removeAt(i);
    return true;
}

bool Layout::move(const QString &view, const QString &id, int index) {
    const int from = isView(view) ? indexOf(view, id) : -1;
    if (from < 0)
        return false;
    QJsonArray &l = list(view);
    index = qBound(0, index, int(l.size()) - 1);
    if (index == from)
        return false;
    const QJsonValue tile = l.takeAt(from);
    l.insert(index, tile);
    return true;
}

bool Layout::setSize(const QString &view, const QString &id, const QString &size) {
    const int i = isView(view) ? indexOf(view, id) : -1;
    if (i < 0 || (size != "normal" && size != "wide"))
        return false;
    QJsonArray &l = list(view);
    QJsonObject tile = l[i].toObject();
    const QString current = tile.value("size").toString("normal");
    if (current == size)
        return false;
    if (size == "wide")
        tile["size"] = "wide";
    else
        tile.remove("size");
    l[i] = tile;
    return true;
}

void Layout::setIds(const QString &view, const QStringList &ids) {
    if (!isView(view))
        return;
    QJsonArray raw;
    for (const QString &id : ids)
        raw.append(QJsonObject{{"entity", id}});
    list(view) = clean(raw);
}
