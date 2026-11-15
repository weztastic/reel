#pragma once

#include <QList>
#include <QString>

#include "plex.h"

// What Reel remembers between runs, in ~/.config/reel/config.json. The file
// holds the Plex token, so it is written readable by the owner only.
struct Config {
    QString clientId;
    QString token;        // the plex.tv account token
    QString serverUrl;
    QString serverToken;  // the server's own token, for servers shared with the account
    QList<Plex::Library> libraries;  // the ones picked from
    bool librariesChosen = false;    // false until the first library list arrives

    static Config load(const QString &path);
    bool save(const QString &path) const;
};

// The XDG autostart entry that plays a video at login. Omarchy starts these
// through uwsm, so it's a plain .desktop file in ~/.config/autostart.
namespace Autostart {
bool enabled(const QString &path);
bool setEnabled(const QString &path, bool enabled);
}  // namespace Autostart
