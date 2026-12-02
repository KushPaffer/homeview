#include "config.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QUrl>

QString Config::defaultDirectory() {
    const QString overridden = qEnvironmentVariable("HOMEVIEW_CONFIG_DIR");
    if (!overridden.isEmpty())
        return overridden;
    const QString base = qEnvironmentVariable("XDG_CONFIG_HOME");
    return (base.isEmpty() ? QDir::homePath() + "/.config" : base) + "/homeview";
}

QString Config::normalizeUrl(const QString &input) {
    QString text = input.trimmed();
    if (text.isEmpty())
        return {};
    if (!text.contains("://"))
        text.prepend("http://");
    QUrl url(text, QUrl::StrictMode);
    if (!url.isValid() || url.host().isEmpty() || (url.scheme() != "http" && url.scheme() != "https"))
        return {};
    // The API lives at the root, so a pasted dashboard link loses its path.
    url.setPath({});
    url.setQuery(QString());
    url.setFragment({});
    url.setUserInfo({});
    QString result = url.toString();
    while (result.endsWith('/'))
        result.chop(1);
    return result;
}

Config Config::load(const QString &directory) {
    Config config;
    QFile file(directory + "/config.json");
    if (!QFileInfo(file).isFile() || !file.open(QIODevice::ReadOnly) || file.size() > 65536)
        return config;
    const QJsonObject o = QJsonDocument::fromJson(file.read(65536)).object();
    config.url = normalizeUrl(o.value("url").toString());
    config.token = o.value("token").toString().trimmed();
    return config;
}

bool Config::save(const QString &directory, QString *error) const {
    // The directory is private first, so the token is never readable by
    // others, not even for the moment between writing and renaming.
    if (!QDir().mkpath(directory)
        || !QFile::setPermissions(directory, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner)) {
        if (error)
            *error = QObject::tr("Could not create %1").arg(directory);
        return false;
    }
    const QJsonObject o{{"url", url}, {"token", token}};
    QSaveFile file(directory + "/config.json");
    if (!file.open(QIODevice::WriteOnly) || file.write(QJsonDocument(o).toJson()) < 0 || !file.commit()) {
        if (error)
            *error = QObject::tr("Could not write %1").arg(file.fileName());
        return false;
    }
    QFile::setPermissions(directory + "/config.json", QFile::ReadOwner | QFile::WriteOwner);
    return true;
}
