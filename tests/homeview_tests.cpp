#include <QJsonArray>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

#include "config.h"
#include "entity.h"
#include "homes.h"
#include "layout.h"
#include "registry.h"

class HomeViewTests : public QObject {
    Q_OBJECT

    static QJsonObject state(const QString &id, const QString &s, const QJsonObject &attributes = {}) {
        return QJsonObject{{"entity_id", id}, {"state", s}, {"attributes", attributes}};
    }

private slots:
    // A huge answer is cut while reading: entities, registry, members.
    void capsWhatHomeAssistantLists() {
        QJsonArray states;
        QJsonArray ids;
        for (int i = 0; i < 300; ++i)
            ids.append(QString("light.l%1").arg(i));
        states.append(QJsonObject{{"entity_id", "light.group"}, {"state", "on"},
                                  {"attributes", QJsonObject{{"entity_id", ids}}}});
        for (int i = 0; i < 15000; ++i)
            states.append(QJsonObject{{"entity_id", QString("sensor.s%1").arg(i)}, {"state", "1"}});
        int total = 0;
        const QJsonArray out = Entity::simplifyAll(states, {}, &total);
        QCOMPARE(out.size(), Entity::kMaxEntities);
        QCOMPARE(total, 15001);
        QCOMPARE(out[0].toObject().value("members").toArray().size(), 64);

        QJsonArray entities;
        for (int i = 0; i < 50000; ++i)
            entities.append(QJsonObject{{"entity_id", QString("sensor.s%1").arg(i)}});
        const Registry registry = RegistryCache::build(entities, {}, {}, {});
        QCOMPARE(registry.size(), 20000);
    }

    void normalizesAddresses() {
        QCOMPARE(Config::normalizeUrl("homeassistant.local:8123"), QString("http://homeassistant.local:8123"));
        QCOMPARE(Config::normalizeUrl(" https://ha.example.org/lovelace/0?x=1 "), QString("https://ha.example.org"));
        QCOMPARE(Config::normalizeUrl("http://192.168.1.5:8123/"), QString("http://192.168.1.5:8123"));
        QVERIFY(Config::normalizeUrl("ftp://ha.local").isEmpty());
        QVERIFY(Config::normalizeUrl("").isEmpty());
    }

    void savesConfigPrivately() {
        QTemporaryDir dir;
        Config c;
        c.url = "http://ha.local:8123";
        c.token = "secret";
        QVERIFY(c.save(dir.path() + "/cfg", nullptr));
        QCOMPARE(QFile::permissions(dir.path() + "/cfg/config.json") & (QFile::ReadOther | QFile::ReadGroup), QFile::Permissions());
        const Config loaded = Config::load(dir.path() + "/cfg");
        QCOMPARE(loaded.url, c.url);
        QCOMPARE(loaded.token, c.token);
    }

    void validatesIds() {
        QVERIFY(Entity::isValidId("light.kitchen_2"));
        QVERIFY(!Entity::isValidId("light"));
        QVERIFY(!Entity::isValidId("Light.Kitchen"));
        QVERIFY(!Entity::isValidId("light.kitchen; rm -rf"));
        QVERIFY(!Entity::isValidId("../light.x"));
    }

    void simplifiesLights() {
        const QJsonObject dimmed = Entity::simplify(state("light.a", "on", {{"friendly_name", "A"}, {"brightness", 128},
                                                                            {"supported_color_modes", QJsonArray{"brightness"}}}));
        QCOMPARE(dimmed["kind"].toString(), QString("toggle"));
        QCOMPARE(dimmed["brightness"].toInt(), 50);
        QVERIFY(dimmed["dimmable"].toBool());
        QVERIFY(dimmed["on"].toBool());
        const QJsonObject plain = Entity::simplify(state("light.b", "off", {{"supported_color_modes", QJsonArray{"onoff"}}}));
        QVERIFY(!plain["dimmable"].toBool());
        QCOMPARE(plain["name"].toString(), QString("b"));
        QVERIFY(!Entity::simplify(state("light.c", "unavailable"))["available"].toBool());
    }

    void cutsLongText() {
        const QJsonObject e = Entity::simplify(state("sensor.x", QString(500, 'a'), {{"friendly_name", QString(500, 'b')}}));
        QVERIFY(e["name"].toString().size() <= 80);
        QVERIFY(e["state"].toString().size() <= 64);
    }

    void resolvesActions() {
        Entity::ServiceCall call;
        QString error;
        const QJsonObject light = Entity::simplify(state("light.a", "on", {{"brightness", 255}}));
        QVERIFY(Entity::resolve(light, "toggle", {}, &call, &error));
        QCOMPARE(call.domain + "." + call.service, QString("light.toggle"));
        QVERIFY(Entity::resolve(light, "brightness", "30", &call, &error));
        QCOMPARE(call.service, QString("turn_on"));
        QCOMPARE(call.data["brightness_pct"].toInt(), 30);
        QVERIFY(Entity::resolve(light, "brightness", "0", &call, &error));
        QCOMPARE(call.service, QString("turn_off"));
        QVERIFY(!Entity::resolve(light, "brightness", "150", &call, &error));

        const QJsonObject climate = Entity::simplify(state("climate.b", "off", {{"min_temp", 10}, {"max_temp", 25}}));
        QVERIFY(Entity::resolve(climate, "toggle", {}, &call, &error));
        QCOMPARE(call.service, QString("turn_on"));
        QVERIFY(Entity::resolve(climate, "temperature", "40", &call, &error));
        QCOMPARE(call.data["temperature"].toDouble(), 25.0);

        const QJsonObject lock = Entity::simplify(state("lock.door", "locked"));
        QVERIFY(Entity::resolve(lock, "toggle", {}, &call, &error));
        QCOMPARE(call.service, QString("unlock"));

        QVERIFY(Entity::resolve(Entity::simplify(state("scene.movie", "x")), "toggle", {}, &call, &error));
        QCOMPARE(call.domain + "." + call.service, QString("scene.turn_on"));
        QVERIFY(Entity::resolve(Entity::simplify(state("button.bell", "x")), "run", {}, &call, &error));
        QCOMPARE(call.service, QString("press"));
        QVERIFY(Entity::resolve(Entity::simplify(state("group.all", "on")), "toggle", {}, &call, &error));
        QCOMPARE(call.domain, QString("homeassistant"));

        QVERIFY(!Entity::resolve(Entity::simplify(state("sensor.t", "3")), "toggle", {}, &call, &error));
        QVERIFY(!Entity::resolve(Entity::simplify(state("cover.c", "open")), "brightness", "3", &call, &error));
        QVERIFY(!Entity::resolve(QJsonObject{}, "toggle", {}, &call, &error));
    }

    void editsLayouts() {
        QTemporaryDir dir;
        QVERIFY(!Layout::exists(dir.path()));
        Layout l;
        QVERIFY(l.add("popup", "light.a"));
        QVERIFY(l.add("popup", "light.b"));
        QVERIFY(l.add("popup", "light.c", 0));
        QVERIFY(!l.add("popup", "light.a"));
        QVERIFY(!l.add("popup", "not an id"));
        QVERIFY(!l.add("sidebar", "light.a"));
        QCOMPARE(l.ids("popup"), QStringList({"light.c", "light.a", "light.b"}));
        QVERIFY(l.move("popup", "light.c", 2));
        QCOMPARE(l.ids("popup"), QStringList({"light.a", "light.b", "light.c"}));
        QVERIFY(l.remove("popup", "light.b"));
        QVERIFY(l.add("window", "climate.x"));
        QVERIFY(l.setSize("window", "climate.x", "wide"));
        QVERIFY(!l.setSize("window", "climate.x", "huge"));
        QVERIFY(l.save(dir.path(), nullptr));

        const Layout loaded = Layout::load(dir.path());
        QCOMPARE(loaded.ids("popup"), QStringList({"light.a", "light.c"}));
        QCOMPARE(loaded.tiles("window")[0].toObject()["size"].toString(), QString("wide"));
    }

    void fillsTiles() {
        const QJsonArray entities = Entity::simplifyAll({state("light.a", "on"), state("Bad Id", "on")});
        QCOMPARE(entities.size(), 1);
        const QJsonArray tiles = Entity::tilesFor({QJsonObject{{"entity", "light.a"}}, QJsonObject{{"entity", "light.gone"}}}, entities);
        QCOMPARE(tiles[0].toObject()["name"].toString(), QString("a"));
        QVERIFY(tiles[1].toObject()["missing"].toBool());
        QCOMPARE(tiles[1].toObject()["size"].toString(), QString("normal"));
    }

    void movesAnOldConnectionIntoTheFirstHome() {
        QTemporaryDir dir;
        const Config c{"http://ha.test:8123", "secret"};
        QVERIFY(c.save(dir.path(), nullptr));
        Layout l;
        l.add("popup", "light.a");
        QVERIFY(l.save(dir.path(), nullptr));

        QCOMPARE(Homes::currentId(dir.path()), Homes::kFirstId);
        const QString home = Homes::currentDirectory(dir.path());
        QCOMPARE(Config::load(home).token, QString("secret"));
        QCOMPARE(Layout::load(home).ids("popup"), QStringList({"light.a"}));
        QVERIFY(!QFile::exists(dir.path() + "/config.json"));
        QCOMPARE(QFileInfo(home).permissions() & (QFile::ReadOther | QFile::ReadGroup), QFile::Permissions());
    }

    void addsSwitchesAndRemovesHomes() {
        QTemporaryDir dir;
        const QString base = dir.path();
        QCOMPARE(Homes::describe(base).size(), 0);
        QVERIFY(Homes::remember(base, Homes::kFirstId, nullptr));
        const QString office = Homes::add(base, nullptr);
        QVERIFY(Homes::isValidId(office));
        QCOMPARE(Homes::currentId(base), office);
        QVERIFY(Homes::use(base, Homes::kFirstId, nullptr));
        QVERIFY(!Homes::use(base, "nope", nullptr));
        QVERIFY(!Homes::use(base, "../x", nullptr));

        Homes::setName(base, office, "Home");
        QVERIFY(Homes::setLabel(base, office, "  Office ", nullptr));
        const QJsonObject row = Homes::describe(base)[1].toObject();
        QCOMPARE(row["title"].toString(), QString("Office"));
        QCOMPARE(row["name"].toString(), QString("Home"));
        QVERIFY(!row.contains("token"));

        const Config officeConfig{"http://office.test", "t"};
        QVERIFY(officeConfig.save(Homes::directory(base, office), nullptr));
        QVERIFY(Homes::use(base, office, nullptr));
        QVERIFY(Homes::remove(base, office, nullptr));
        QVERIFY(!QFile::exists(Homes::directory(base, office)));
        QCOMPARE(Homes::currentId(base), Homes::kFirstId);
        QVERIFY(!Homes::remove(base, "../..", nullptr));
    }
};

QTEST_GUILESS_MAIN(HomeViewTests)
#include "homeview_tests.moc"
