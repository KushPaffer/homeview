#pragma once

#include <QJsonArray>
#include <QString>
#include <QStringList>

// Which tiles each view shows, in order. "popup" is the small view the bar
// icon opens, "window" the app. Lives in ~/.config/homeview/layout.json:
//   {"popup": [{"entity": "light.kitchen"}],
//    "window": [{"entity": "climate.living_room", "size": "wide"}]}
// Both the app and the bar widget change it, so every change re-reads the
// file first and writes it atomically.
class Layout {
public:
    static bool isView(const QString &view) { return view == "popup" || view == "window"; }

    static bool exists(const QString &directory);
    static Layout load(const QString &directory);
    bool save(const QString &directory, QString *error) const;

    QJsonArray tiles(const QString &view) const;
    QStringList ids(const QString &view) const;

    // Each returns false when nothing changed.
    bool add(const QString &view, const QString &id, int index = -1);
    bool remove(const QString &view, const QString &id);
    bool move(const QString &view, const QString &id, int index);
    // "normal" or "wide"; only the window has room for wide tiles.
    bool setSize(const QString &view, const QString &id, const QString &size);
    void setIds(const QString &view, const QStringList &ids);

private:
    int indexOf(const QString &view, const QString &id) const;
    QJsonArray m_popup, m_window;
    QJsonArray &list(const QString &view) { return view == "popup" ? m_popup : m_window; }
    const QJsonArray &list(const QString &view) const { return view == "popup" ? m_popup : m_window; }
};
