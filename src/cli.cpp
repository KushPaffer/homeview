// Commands that need no display, so the bar widget, scripts, and agents can
// read and switch the house. Follows Hype's src/cli.cpp.
#include "cli.h"

#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTextStream>
#include <QThread>
#include <algorithm>

#include "client.h"
#include "config.h"
#include "entity.h"
#include "homes.h"
#include "layout.h"

namespace {

const char *kUsage =
    "Usage: homeview [open]                     open the window\n"
    "       homeview status [--json] [--view popup|window]\n"
    "                                           the tiles of a view and their states\n"
    "       homeview entities [--json] [--all] [<filter>]\n"
    "                                           every entity Home Assistant has\n"
    "       homeview call <entity> <action> [value] [--json]\n"
    "       --home <id> with status, entities, call, tiles, or setup acts on that home,\n"
    "                   not the selected one (homeview homes lists the ids)\n"
    "                                           toggle, on, off, brightness <0-100>,\n"
    "                                           temperature <deg>, open, close, stop,\n"
    "                                           playpause, next, previous, lock, unlock, run\n"
    "       homeview tiles <popup|window> [list] [--json]\n"
    "       homeview tiles <popup|window> add <entity> [index]\n"
    "       homeview tiles <popup|window> remove <entity>\n"
    "       homeview tiles <popup|window> move <entity> <index>\n"
    "       homeview tiles window size <entity> <normal|wide>\n"
    "       homeview setup --url <address>      reads the access token from stdin\n"
    "       homeview homes [list] [--json]      every Home Assistant HomeView knows\n"
    "       homeview homes use <id>             show another one, in the window and the bar\n"
    "       homeview homes add [--url <address>]  a new one (token from stdin with --url)\n"
    "       homeview homes remove <id>          forget one, with its tiles\n"
    "       homeview homes name <id> [<name>]   your own name for it (none: Home Assistant's)\n"
    "       homeview bar install                add the icon to the Omarchy bar\n"
    "       homeview skill install              install the agent skill for Claude Code\n";

int fail(const QString &message, bool json) {
    QTextStream err(stderr);
    if (json)
        err << QJsonDocument(QJsonObject{{"error", message}}).toJson(QJsonDocument::Compact) << "\n";
    else
        err << "homeview: " << message << "\n";
    return 1;
}

// The home this command acts on, fixed once when it starts: the one named
// with --home, or the one selected at that moment. A switch to another
// home meanwhile never redirects a running command.
QString g_home;

// That home's directory, with its connection, tiles, and cache.
QString homeDirectory() {
    return Homes::directory(Config::defaultDirectory(), g_home);
}

Snapshot fetchOnce() {
    Client client;
    client.setConfig(Config::load(homeDirectory()));
    client.setCacheDirectory(homeDirectory());
    Snapshot result;
    QEventLoop loop;
    bool finished = false;
    client.fetch([&](const Snapshot &s) {
        result = s;
        finished = true;
        loop.quit();
    });
    if (!finished)
        loop.exec();
    return result;
}

// The first time Home Assistant answers, both views get a few tiles to start
// with, so the bar isn't empty; after that the layout is the user's.
Layout layoutFor(const Snapshot &s) {
    const QString dir = homeDirectory();
    if (!Layout::exists(dir) && s.online) {
        Layout seeded;
        seeded.setIds("popup", Entity::suggestedPopup(s.entities));
        seeded.setIds("window", Entity::suggestedWindow(s.entities));
        seeded.save(dir, nullptr);
        return seeded;
    }
    return Layout::load(dir);
}

QString stateText(const QJsonObject &e) {
    if (e.value("missing").toBool())
        return "missing";
    QString text = e.value("state").toString();
    if (e.contains("brightness") && e.value("on").toBool())
        text += QString(" %1 %").arg(e.value("brightness").toInt());
    if (e.contains("current"))
        text += QString(" %1 %2").arg(e.value("current").toDouble()).arg(e.value("unit").toString());
    else if (e.contains("unit"))
        text += " " + e.value("unit").toString();
    if (e.contains("target"))
        text += QString(" -> %1").arg(e.value("target").toDouble());
    return text;
}

// The bar widget reads this too, so Home Assistant being down still prints
// JSON on stdout; the exit code and stderr say that it failed.
int status(const QStringList &args, bool json) {
    const int at = args.indexOf("--view");
    const QString view = at >= 0 ? args.value(at + 1) : "popup";
    if (!Layout::isView(view))
        return fail("--view is popup or window", json);
    const Snapshot s = fetchOnce();
    const QString base = Config::defaultDirectory();
    if (s.online && !s.locationName.isEmpty())
        Homes::setName(base, g_home, s.locationName);
    const QJsonArray tiles = Entity::tilesFor(layoutFor(s).tiles(view), s.entities);
    int on = 0;
    for (const auto &t : tiles)
        if (t.toObject().value("on").toBool())
            ++on;
    QTextStream out(stdout);
    if (json) {
        const QJsonObject o{
            {"configured", s.configured}, {"online", s.online}, {"errorCode", s.errorCode},
            {"error", s.error}, {"locationName", s.locationName}, {"version", s.version},
            {"view", view}, {"tiles", tiles}, {"onCount", on}, {"entityCount", s.entities.size()}, {"entitiesTotal", std::max(s.entitiesTotal, int(s.entities.size()))},
            {"home", g_home}, {"homes", Homes::describe(base)},
        };
        out << QJsonDocument(o).toJson(QJsonDocument::Compact) << "\n";
        out.flush();
        return s.online ? 0 : fail(s.configured ? s.error : "not set up, run homeview setup or open the window", true);
    }
    if (!s.configured)
        return fail("not set up, run homeview setup or open the window", false);
    if (!s.online)
        return fail(s.error, false);
    out << (s.locationName.isEmpty() ? "Home Assistant" : s.locationName) << "  (" << s.version << ", "
        << s.entities.size() << " entities)\n";
    for (const auto &value : tiles) {
        const QJsonObject t = value.toObject();
        out << QString("  %1  %2  %3").arg(t.value("id").toString(), -36).arg(t.value("name").toString(), -28)
                   .arg(stateText(t))
            << "\n";
    }
    return 0;
}

int entities(QStringList args, bool json) {
    // Settings and diagnostics only with --all, as in Home Assistant's own
    // entity pickers.
    const bool all = args.removeAll("--all") > 0;
    const QString filter = args.value(1).toLower();
    const Snapshot s = fetchOnce();
    if (!s.online)
        return fail(s.configured ? s.error : "not set up", json);
    QJsonArray list;
    for (const auto &value : s.entities) {
        const QJsonObject e = value.toObject();
        if (!all && e.value("technical").toBool())
            continue;
        const QString hay = (e.value("id").toString() + " " + e.value("name").toString() + " "
                             + e.value("area").toString()).toLower();
        if (!filter.isEmpty() && !hay.contains(filter))
            continue;
        QJsonObject row{{"id", e.value("id")}, {"name", e.value("name")}, {"domain", e.value("domain")},
                        {"kind", e.value("kind")}, {"state", e.value("state")}};
        for (const char *key : {"unit", "area", "device", "deviceClass", "group", "technical"})
            if (e.contains(key))
                row[key] = e.value(key);
        list.append(row);
    }
    // By area, then name, so a room's things are together.
    QList<QJsonObject> sorted;
    for (const auto &value : list)
        sorted << value.toObject();
    std::stable_sort(sorted.begin(), sorted.end(), [](const QJsonObject &a, const QJsonObject &b) {
        const QString aa = a.value("area").toString(), ba = b.value("area").toString();
        if (aa != ba)
            return aa.isEmpty() != ba.isEmpty() ? !aa.isEmpty() : aa.localeAwareCompare(ba) < 0;
        return a.value("name").toString().localeAwareCompare(b.value("name").toString()) < 0;
    });
    list = QJsonArray();
    for (const auto &e : sorted)
        list.append(e);
    QTextStream out(stdout);
    if (json) {
        out << QJsonDocument(list).toJson(QJsonDocument::Compact) << "\n";
        return 0;
    }
    for (const auto &value : list) {
        const QJsonObject e = value.toObject();
        out << QString("%1  %2  %3  %4").arg(e.value("id").toString(), -40).arg(e.value("name").toString(), -28)
                   .arg(e.value("area").toString(), -18).arg(e.value("state").toString())
            << "\n";
    }
    return 0;
}

int call(const QStringList &args, bool json) {
    const QString id = args.value(1), action = args.value(2), value = args.value(3);
    if (id.isEmpty() || action.isEmpty() || args.size() > 4)
        return fail("usage: homeview call <entity> <action> [value]", json);
    Client client;
    client.setConfig(Config::load(homeDirectory()));
    QEventLoop loop;
    QString error;
    bool finished = false;
    // The current state decides what a toggle means for a thermostat or a lock.
    client.fetchEntity(id, [&](const QJsonObject &entity, const QString &fetchError) {
        Entity::ServiceCall serviceCall;
        if (!fetchError.isEmpty() || !Entity::resolve(entity, action, value, &serviceCall, &error)) {
            if (!fetchError.isEmpty())
                error = fetchError;
            finished = true;
            loop.quit();
            return;
        }
        client.call(serviceCall, [&](const QString &callError) {
            error = callError;
            finished = true;
            loop.quit();
        });
    });
    if (!finished)
        loop.exec();
    if (!error.isEmpty())
        return fail(error, json);
    if (json)
        QTextStream(stdout) << QJsonDocument(QJsonObject{{"ok", true}}).toJson(QJsonDocument::Compact) << "\n";
    return 0;
}

int tiles(const QStringList &args, bool json) {
    const QString view = args.value(1), verb = args.value(2, "list"), id = args.value(3);
    if (!Layout::isView(view))
        return fail("the view is popup or window", json);
    const QString dir = homeDirectory();
    Layout layout = Layout::load(dir);
    QTextStream out(stdout);
    if (verb == "list") {
        if (json) {
            out << QJsonDocument(layout.tiles(view)).toJson(QJsonDocument::Compact) << "\n";
        } else {
            for (const auto &value : layout.tiles(view)) {
                const QJsonObject t = value.toObject();
                out << t.value("entity").toString() << (t.value("size").toString() == "wide" ? "  wide" : "") << "\n";
            }
        }
        return 0;
    }
    if (!Entity::isValidId(id))
        return fail("expected an entity id such as light.kitchen", json);
    bool ok = true;
    bool changed = false;
    if (verb == "add") {
        const int index = args.size() > 4 ? args.value(4).toInt(&ok) : -1;
        changed = ok && layout.add(view, id, index);
    } else if (verb == "remove") {
        changed = layout.remove(view, id);
    } else if (verb == "move") {
        const int index = args.value(4).toInt(&ok);
        changed = ok && layout.move(view, id, index);
    } else if (verb == "size") {
        changed = layout.setSize(view, id, args.value(4));
    } else {
        return fail("unknown tiles command " + verb, json);
    }
    if (!ok)
        return fail("the index must be a number", json);
    QString error;
    // Writing the file at least once, even unchanged, means the starting
    // tiles are never seeded over a layout the user has begun to change.
    if (!layout.save(dir, &error))
        return fail(error, json);
    if (json)
        out << QJsonDocument(QJsonObject{{"ok", true}, {"changed", changed}, {"tiles", layout.tiles(view)}})
                   .toJson(QJsonDocument::Compact) << "\n";
    return 0;
}

int setup(const QStringList &args, bool json) {
    const QString base = Config::defaultDirectory();
    Config c = Config::load(homeDirectory());
    for (int i = 1; i < args.size(); ++i) {
        if (args[i] == "--url" && i + 1 < args.size())
            c.url = Config::normalizeUrl(args[++i]);
        else
            return fail("unknown option " + args[i], json);
    }
    // The token comes on stdin, so it never shows up in the process list
    // or the shell history.
    QTextStream in(stdin);
    const QString token = in.readLine().trimmed();
    if (!token.isEmpty())
        c.token = token;
    if (c.url.isEmpty() || c.token.isEmpty())
        return fail("--url and an access token on stdin are needed", json);
    QString error;
    if (!Homes::remember(base, g_home, &error) || !c.save(homeDirectory(), &error))
        return fail(error, json);
    return status({"status"}, json);
}

int homes(const QStringList &args, bool json) {
    const QString base = Config::defaultDirectory();
    const QString verb = args.value(1, "list");
    QString error;
    if (verb == "use" && args.size() == 3) {
        if (!Homes::use(base, args[2], &error))
            return fail(error, json);
    } else if (verb == "remove" && args.size() == 3) {
        if (!Homes::remove(base, args[2], &error))
            return fail(error, json);
    } else if (verb == "add" && (args.size() == 2 || (args.size() == 4 && args[2] == "--url"))) {
        Config c;
        if (args.size() == 4) {
            c.url = Config::normalizeUrl(args[3]);
            c.token = QTextStream(stdin).readLine().trimmed();
            if (c.url.isEmpty() || c.token.isEmpty())
                return fail("--url and an access token on stdin are needed", json);
        }
        const QString id = Homes::add(base, &error);
        if (id.isEmpty() || (c.isComplete() && !c.save(Homes::directory(base, id), &error)))
            return fail(error, json);
    } else if (verb == "name" && (args.size() == 3 || args.size() == 4)) {
        if (!Homes::setLabel(base, args[2], args.value(3), &error))
            return fail(error, json);
    } else if (verb != "list" || args.size() > 2) {
        return fail("usage: homeview homes [list|use <id>|add [--url <address>]|remove <id>|name <id> [<name>]]", json);
    }
    const QJsonArray list = Homes::describe(base);
    QTextStream out(stdout);
    if (json) {
        out << QJsonDocument(list).toJson(QJsonDocument::Compact) << "\n";
        return 0;
    }
    for (const auto &value : list) {
        const QJsonObject h = value.toObject();
        out << (h.value("current").toBool() ? "* " : "  ")
            << QString("%1  %2  %3").arg(h.value("id").toString(), -14)
                   .arg(h.value("title").toString().isEmpty() ? "-" : h.value("title").toString(), -24)
                   .arg(h.value("url").toString().isEmpty() ? "not set up" : h.value("url").toString())
            << "\n";
    }
    return 0;
}

// Copies the bundled bar widget into Omarchy's plugin directory and puts it
// on the bar. The shell picks plugins up a moment after they appear, so the
// placement is retried for a few seconds.
int installBar() {
    const QString base = qEnvironmentVariable("XDG_CONFIG_HOME").isEmpty()
                             ? QDir::homePath() + "/.config" : qEnvironmentVariable("XDG_CONFIG_HOME");
    const QString dir = base + "/omarchy/plugins/kushpaffer.homeview";
    for (const char *file : {"manifest.json", "BarWidget.qml", "i18n/en.json", "i18n/de.json"}) {
        QFile source(QString(":/bar/") + file);
        const QString path = dir + "/" + QString::fromLatin1(file);
        QDir().mkpath(QFileInfo(path).absolutePath());
        QSaveFile target(path);
        if (!source.open(QIODevice::ReadOnly) || !target.open(QIODevice::WriteOnly)
            || target.write(source.readAll()) < 0 || !target.commit())
            return fail("could not write " + path, false);
    }
    QTextStream out(stdout);
    out << "Installed the bar widget in " << dir << "\n";
    if (QStandardPaths::findExecutable("omarchy").isEmpty()) {
        out << "Omarchy isn't installed, so the widget wasn't put on a bar.\n";
        return 0;
    }
    for (int attempt = 0; attempt < 10; ++attempt) {
        QProcess put;
        put.start("omarchy", {"bar", "put", "kushpaffer.homeview"});
        put.waitForFinished(5000);
        if (put.exitCode() == 0) {
            out << QString::fromUtf8(put.readAllStandardOutput());
            return 0;
        }
        QThread::msleep(700);
    }
    return fail("Omarchy didn't pick up the widget; run omarchy bar put kushpaffer.homeview", false);
}

int installSkill() {
    QFile source(":/skill/SKILL.md");
    if (!source.open(QIODevice::ReadOnly))
        return fail("the bundled skill is missing", false);
    const QString dir = QDir::homePath() + "/.claude/skills/homeview";
    QDir().mkpath(dir);
    QSaveFile target(dir + "/SKILL.md");
    if (!target.open(QIODevice::WriteOnly) || target.write(source.readAll()) < 0 || !target.commit())
        return fail("could not write " + target.fileName(), false);
    QTextStream(stdout) << "Installed " << target.fileName() << "\n";
    return 0;
}

} // namespace

bool isGuiCommand(const QStringList &args) {
    return args.isEmpty() || args.first() == "open";
}

int runCli(QStringList args) {
    const bool json = args.removeAll("--json") > 0;
    const QString base = Config::defaultDirectory();
    const qsizetype at = args.indexOf("--home");
    if (at >= 0) {
        g_home = args.value(at + 1);
        args.remove(at, std::min<qsizetype>(2, args.size() - at));
        if (!Homes::isValidId(g_home) || Homes::load(base).indexOf(g_home) < 0)
            return fail(QString("no home with the id %1").arg(g_home.left(32)), json);
    } else {
        g_home = Homes::currentId(base);
    }
    const QString command = args.value(0);
    if (command == "status")
        return status(args, json);
    if (command == "entities" && args.size() <= 3)
        return entities(args, json);
    if (command == "call")
        return call(args, json);
    if (command == "tiles")
        return tiles(args, json);
    if (command == "setup")
        return setup(args, json);
    if (command == "homes")
        return homes(args, json);
    if (command == "bar" && args.value(1) == "install" && args.size() == 2)
        return installBar();
    if (command == "skill" && args.value(1) == "install" && args.size() == 2)
        return installSkill();
    if (command == "help" || command == "--help" || command == "-h") {
        QTextStream(stdout) << kUsage;
        return 0;
    }
    QTextStream(stderr) << kUsage;
    return 1;
}
