#include "config.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUuid>

Config Config::load(const QString &path) {
    Config config;
    QFile file(path);
    if (file.open(QIODevice::ReadOnly)) {
        const auto object = QJsonDocument::fromJson(file.readAll()).object();
        config.clientId = object.value("clientId").toString();
        config.token = object.value("token").toString();
        config.serverUrl = object.value("serverUrl").toString();
        config.serverToken = object.value("serverToken").toString();
        config.librariesChosen = object.value("librariesChosen").toBool();
        for (const auto &value : object.value("libraries").toArray()) {
            const auto library = value.toObject();
            config.libraries.append({library.value("key").toString(), library.value("title").toString(),
                                     library.value("type").toString()});
        }
    }
    // Plex tells devices apart by this id, so it stays the same for good.
    if (config.clientId.isEmpty())
        config.clientId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    return config;
}

bool Config::save(const QString &path) const {
    QJsonArray libraryArray;
    for (const auto &library : libraries)
        libraryArray.append(QJsonObject{{"key", library.key}, {"title", library.title}, {"type", library.type}});
    const QJsonObject object{{"clientId", clientId},       {"token", token},
                             {"serverUrl", serverUrl},     {"serverToken", serverToken},
                             {"libraries", libraryArray},  {"librariesChosen", librariesChosen}};

    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    file.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
    file.write(QJsonDocument(object).toJson());
    return file.commit();
}

namespace Autostart {

bool enabled(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const QString contents = QString::fromUtf8(file.readAll());
    return !contents.contains(QRegularExpression("^Hidden\\s*=\\s*true", QRegularExpression::MultilineOption));
}

bool setEnabled(const QString &path, bool on) {
    if (!on)
        return !QFileInfo::exists(path) || QFile::remove(path);

    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    file.write("[Desktop Entry]\n"
               "Type=Application\n"
               "Name=Reel\n"
               "Comment=Play a random video from Plex at login\n"
               "Exec=reel --autostart\n"
               "Icon=reel\n"
               "Terminal=false\n");
    return file.commit();
}

}  // namespace Autostart
