#pragma once

#include <QByteArray>
#include <QList>
#include <QNetworkRequest>
#include <QString>
#include <QUrl>
#include <optional>

// The small part of the Plex API Reel speaks, as pure functions over the JSON
// Plex returns, so tests can feed them canned responses.
namespace Plex {

struct Library {
    QString key, title, type;  // type is "movie" or "show"
};

struct Server {
    QString name, uri, token;
    bool local = false;
};

struct Item {
    QString type;  // "movie" or "episode"
    QString title, show, ratingKey, partKey;
    int year = 0, season = -1, episode = -1;
};

struct Pin {
    qint64 id = 0;
    QString code, authToken;
};

// Video libraries only; music and photo libraries are left out.
QList<Library> parseLibraries(const QByteArray &json);

// Servers from plex.tv's resource list, each with its best connection:
// local before remote, direct before relayed.
QList<Server> parseServers(const QByteArray &json);

// MediaContainer.totalSize, or -1 when the response isn't a container.
int parseTotal(const QByteArray &json);

// The first video in a container; partKey is empty when the listing left out
// the media, and the item's own metadata has to be fetched.
std::optional<Item> parseItem(const QByteArray &json);

std::optional<Pin> parsePin(const QByteArray &json);

// "192.168.1.20" becomes "http://192.168.1.20:32400"; a URL with a scheme is
// kept as typed, minus any trailing slash.
QString normalizeServerUrl(const QString &text);

// Plex's metadata type for the videos in a library: movies, or the episodes
// of a show library rather than the shows themselves.
int itemType(const QString &libraryType);

// The headers Plex expects from every client, plus the token when there is one.
QNetworkRequest request(const QUrl &url, const QString &clientId, const QString &token = {});

}  // namespace Plex
