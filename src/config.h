#pragma once

#include <QString>

// Where Home Assistant is and the long-lived access token HomeView signs in
// with. Lives in ~/.config/homeview/config.json, readable only by the user,
// because the token can control the whole house.
struct Config {
    QString url;    // e.g. http://homeassistant.local:8123, no trailing slash
    QString token;

    bool isComplete() const { return !url.isEmpty() && !token.isEmpty(); }

    // HOMEVIEW_CONFIG_DIR overrides the directory, for tests.
    static QString defaultDirectory();
    static Config load(const QString &directory);
    bool save(const QString &directory, QString *error) const;

    // Accepts "homeassistant.local:8123" or a full URL and returns
    // "http://homeassistant.local:8123", or an empty string when it isn't an
    // http(s) address.
    static QString normalizeUrl(const QString &input);
};
