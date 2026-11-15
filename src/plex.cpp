#include "plex.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSysInfo>

namespace Plex {

static QJsonObject container(const QByteArray &json) {
    return QJsonDocument::fromJson(json).object().value("MediaContainer").toObject();
}

// Plex sends keys and indexes sometimes as numbers and sometimes as strings.
static QString text(const QJsonValue &value) {
    return value.isDouble() ? QString::number(value.toInteger()) : value.toString();
}

QList<Library> parseLibraries(const QByteArray &json) {
    QList<Library> libraries;
    for (const auto &value : container(json).value("Directory").toArray()) {
        const auto object = value.toObject();
        const QString type = object.value("type").toString();
        if (type == "movie" || type == "show")
            libraries.append({text(object.value("key")), object.value("title").toString(), type});
    }
    return libraries;
}

QList<Server> parseServers(const QByteArray &json) {
    QList<Server> servers;
    for (const auto &value : QJsonDocument::fromJson(json).array()) {
        const auto object = value.toObject();
        if (!object.value("provides").toString().split(',').contains("server"))
            continue;

        QJsonObject best;
        int bestRank = -1;
        for (const auto &c : object.value("connections").toArray()) {
            const auto connection = c.toObject();
            const int rank = (connection.value("relay").toBool() ? 0 : 2) + (connection.value("local").toBool() ? 1 : 0);
            if (rank > bestRank) {
                bestRank = rank;
                best = connection;
            }
        }
        if (bestRank < 0)
            continue;
        servers.append({object.value("name").toString(), normalizeServerUrl(best.value("uri").toString()),
                        object.value("accessToken").toString(), best.value("local").toBool()});
    }
    return servers;
}

int parseTotal(const QByteArray &json) {
    const auto object = container(json);
    if (object.isEmpty())
        return -1;
    const auto total = object.value("totalSize");
    if (total.isDouble())
        return total.toInt();
    if (total.isString())
        return total.toString().toInt();
    return object.value("size").toInt(-1);
}

std::optional<Item> parseItem(const QByteArray &json) {
    const auto metadata = container(json).value("Metadata").toArray();
    if (metadata.isEmpty())
        return std::nullopt;
    const auto object = metadata.first().toObject();

    Item item;
    item.type = object.value("type").toString();
    item.title = object.value("title").toString();
    item.show = object.value("grandparentTitle").toString();
    item.ratingKey = text(object.value("ratingKey"));
    item.year = object.value("year").toInt();
    item.season = object.value("parentIndex").toInt(-1);
    item.episode = object.value("index").toInt(-1);

    const auto media = object.value("Media").toArray();
    if (!media.isEmpty()) {
        const auto parts = media.first().toObject().value("Part").toArray();
        if (!parts.isEmpty())
            item.partKey = parts.first().toObject().value("key").toString();
    }
    return item;
}

std::optional<Pin> parsePin(const QByteArray &json) {
    const auto object = QJsonDocument::fromJson(json).object();
    if (!object.value("id").isDouble())
        return std::nullopt;
    return Pin{object.value("id").toInteger(), object.value("code").toString(),
               object.value("authToken").toString()};
}

QString normalizeServerUrl(const QString &input) {
    QString text = input.trimmed();
    while (text.endsWith('/'))
        text.chop(1);
    if (text.isEmpty())
        return {};
    if (!text.contains("://")) {
        QUrl url("http://" + text);
        if (url.port() < 0)
            url.setPort(32400);
        return url.toString();
    }
    return text;
}

int itemType(const QString &libraryType) {
    return libraryType == "show" ? 4 : 1;
}

QNetworkRequest request(const QUrl &url, const QString &clientId, const QString &token) {
    QNetworkRequest request(url);
    request.setRawHeader("Accept", "application/json");
    request.setRawHeader("X-Plex-Product", "Reel");
    request.setRawHeader("X-Plex-Version", QCoreApplication::applicationVersion().toUtf8());
    request.setRawHeader("X-Plex-Client-Identifier", clientId.toUtf8());
    request.setRawHeader("X-Plex-Platform", "Linux");
    request.setRawHeader("X-Plex-Device-Name", QSysInfo::machineHostName().toUtf8());
    if (!token.isEmpty())
        request.setRawHeader("X-Plex-Token", token.toUtf8());
    request.setTransferTimeout(15000);
    return request;
}

}  // namespace Plex
