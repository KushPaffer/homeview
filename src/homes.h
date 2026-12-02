#pragma once

#include <QJsonArray>
#include <QList>
#include <QString>

// Several Home Assistants (home, office, a holiday flat), each with its own
// connection, tiles, and registry cache in a directory of its own:
//
//   ~/.config/homeview/homes.json          which one is shown, and the order
//   ~/.config/homeview/homes/<id>/         config.json, layout.json, registry.json
//
// The window and the bar's commands always use the current one, so
// switching in either place switches both.
struct Home {
    QString id;
    QString name;   // Home Assistant's location name, remembered for the list
    QString label;  // the user's own name for it, which wins
};

struct HomeList {
    QString current;
    QList<Home> homes;

    int indexOf(const QString &id) const;
};

namespace Homes {

// The id of the first home, and of the one set up before there were several.
inline const QString kFirstId = QStringLiteral("home");

bool isValidId(const QString &id);

// Reads homes.json. The first time, a connection set up before HomeView
// knew several homes is moved into the first home's directory.
HomeList load(const QString &base);
bool save(const QString &base, const HomeList &list, QString *error);

QString directory(const QString &base, const QString &id);
// The current home's id; the first home's while there is none yet.
QString currentId(const QString &base);
QString currentDirectory(const QString &base);

// Adds the home to the list if it isn't there yet, so a connection saved
// into its directory shows up; it becomes current when none is.
bool remember(const QString &base, const QString &id, QString *error);
// A new, empty home, made current. Returns its id, or an empty string.
QString add(const QString &base, QString *error);
bool use(const QString &base, const QString &id, QString *error);
// Forgets the home and deletes its directory (connection, tiles, cache).
bool remove(const QString &base, const QString &id, QString *error);
// Remembers Home Assistant's name for the home; does nothing when unchanged.
void setName(const QString &base, const QString &id, const QString &name);

// The user's own name for a home; empty goes back to Home Assistant's.
bool setLabel(const QString &base, const QString &id, const QString &label, QString *error);

// Every home with its label (own name, else Home Assistant's, else the
// host), address, and whether it is current, for the
// window, the bar, and `homeview homes`. Never the token.
QJsonArray describe(const QString &base);

} // namespace Homes
