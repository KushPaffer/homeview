#include "homes.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUrl>

#include "config.h"

namespace {
constexpr qint64 kMaxFile = 65536;
constexpr int kMaxHomes = 32;

const QFile::Permissions kPrivateDir = QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner;

HomeList parse(const QByteArray &data) {
    HomeList list;
    const QJsonObject o = QJsonDocument::fromJson(data).object();
    for (const auto &value : o.value("homes").toArray()) {
        const QJsonObject h = value.toObject();
        const QString id = h.value("id").toString();
        if (!Homes::isValidId(id) || list.indexOf(id) >= 0 || list.homes.size() >= kMaxHomes)
            continue;
        list.homes.append({id, h.value("name").toString().simplified().left(64),
                           h.value("label").toString().simplified().left(64)});
    }
    list.current = o.value("current").toString();
    if (list.indexOf(list.current) < 0)
        list.current = list.homes.isEmpty() ? QString() : list.homes.first().id;
    return list;
}

// A connection from before there were several homes lives directly in the
// base directory; it becomes the first home.
void migrate(const QString &base) {
    if (!QFileInfo(base + "/config.json").isFile())
        return;
    const QString target = Homes::directory(base, Homes::kFirstId);
    if (!QDir().mkpath(target))
        return;
    QFile::setPermissions(base + "/homes", kPrivateDir);
    QFile::setPermissions(target, kPrivateDir);
    for (const char *file : {"config.json", "layout.json", "registry.json"}) {
        const QString from = base + "/" + file, to = target + "/" + file;
        if (QFileInfo(from).isFile() && !QFileInfo::exists(to))
            QFile::rename(from, to);
    }
    HomeList list;
    list.current = Homes::kFirstId;
    list.homes.append({Homes::kFirstId, {}, {}});
    Homes::save(base, list, nullptr);
}
} // namespace

int HomeList::indexOf(const QString &id) const {
    for (int i = 0; i < homes.size(); ++i)
        if (homes[i].id == id)
            return i;
    return -1;
}

namespace Homes {

bool isValidId(const QString &id) {
    static const QRegularExpression pattern("^[a-z0-9][a-z0-9-]{0,31}$");
    return pattern.match(id).hasMatch();
}

QString directory(const QString &base, const QString &id) {
    return base + "/homes/" + id;
}

HomeList load(const QString &base) {
    const QString path = base + "/homes.json";
    if (!QFileInfo::exists(path))
        migrate(base);
    QFile file(path);
    if (!QFileInfo(file).isFile() || !file.open(QIODevice::ReadOnly) || file.size() > kMaxFile)
        return {};
    return parse(file.read(kMaxFile));
}

bool save(const QString &base, const HomeList &list, QString *error) {
    if (!QDir().mkpath(base + "/homes") || !QFile::setPermissions(base, kPrivateDir)
        || !QFile::setPermissions(base + "/homes", kPrivateDir)) {
        if (error)
            *error = QObject::tr("Could not create %1").arg(base);
        return false;
    }
    QJsonArray homes;
    for (const Home &h : list.homes) {
        QJsonObject o{{"id", h.id}};
        if (!h.name.isEmpty())
            o["name"] = h.name;
        if (!h.label.isEmpty())
            o["label"] = h.label;
        homes.append(o);
    }
    QSaveFile file(base + "/homes.json");
    if (!file.open(QIODevice::WriteOnly)
        || file.write(QJsonDocument(QJsonObject{{"current", list.current}, {"homes", homes}}).toJson()) < 0
        || !file.commit()) {
        if (error)
            *error = QObject::tr("Could not write %1").arg(file.fileName());
        return false;
    }
    return true;
}

QString currentId(const QString &base) {
    const HomeList list = load(base);
    return list.current.isEmpty() ? kFirstId : list.current;
}

QString currentDirectory(const QString &base) {
    return directory(base, currentId(base));
}

bool remember(const QString &base, const QString &id, QString *error) {
    HomeList list = load(base);
    if (list.indexOf(id) >= 0 && !list.current.isEmpty())
        return true;
    if (list.indexOf(id) < 0)
        list.homes.append({id, {}, {}});
    if (list.current.isEmpty())
        list.current = id;
    return save(base, list, error);
}

QString add(const QString &base, QString *error) {
    HomeList list = load(base);
    if (list.homes.size() >= kMaxHomes) {
        if (error)
            *error = QObject::tr("HomeView keeps at most %1 homes").arg(kMaxHomes);
        return {};
    }
    // A connection saved before homes.json existed is the first home.
    if (list.homes.isEmpty() && QFileInfo(directory(base, kFirstId) + "/config.json").isFile())
        list.homes.append({kFirstId, {}, {}});
    QString id;
    do {
        id = QString("home-%1").arg(QRandomGenerator::global()->bounded(0x100000, 0xffffff), 0, 16);
    } while (list.indexOf(id) >= 0 || QFileInfo::exists(directory(base, id)));
    list.homes.append({id, {}, {}});
    list.current = id;
    return save(base, list, error) ? id : QString();
}

bool use(const QString &base, const QString &id, QString *error) {
    HomeList list = load(base);
    if (list.indexOf(id) < 0) {
        if (error)
            *error = QObject::tr("There is no home %1").arg(id);
        return false;
    }
    if (list.current == id)
        return true;
    list.current = id;
    return save(base, list, error);
}

bool remove(const QString &base, const QString &id, QString *error) {
    HomeList list = load(base);
    const int at = list.indexOf(id);
    if (at < 0 || !isValidId(id)) {
        if (error)
            *error = QObject::tr("There is no home %1").arg(id);
        return false;
    }
    list.homes.removeAt(at);
    if (list.current == id)
        list.current = list.homes.isEmpty() ? QString() : list.homes.value(qMax(0, at - 1)).id;
    if (!save(base, list, error))
        return false;
    QDir(directory(base, id)).removeRecursively();
    return true;
}

void setName(const QString &base, const QString &id, const QString &name) {
    const QString clean = name.simplified().left(64);
    HomeList list = load(base);
    const int at = list.indexOf(id);
    if (at < 0 || clean.isEmpty() || list.homes[at].name == clean)
        return;
    list.homes[at].name = clean;
    save(base, list, nullptr);
}

bool setLabel(const QString &base, const QString &id, const QString &label, QString *error) {
    HomeList list = load(base);
    const int at = list.indexOf(id);
    if (at < 0) {
        if (error)
            *error = QObject::tr("There is no home %1").arg(id);
        return false;
    }
    const QString clean = label.simplified().left(64);
    if (list.homes[at].label == clean)
        return true;
    list.homes[at].label = clean;
    return save(base, list, error);
}

QJsonArray describe(const QString &base) {
    const HomeList list = load(base);
    QJsonArray out;
    for (const Home &h : list.homes) {
        const QString url = Config::load(directory(base, h.id)).url;
        const QString host = QUrl(url).host();
        out.append(QJsonObject{{"id", h.id}, {"name", h.name}, {"label", h.label}, {"url", url}, {"host", host},
                               {"title", !h.label.isEmpty() ? h.label : !h.name.isEmpty() ? h.name : host},
                               {"current", h.id == list.current}});
    }
    return out;
}

} // namespace Homes
