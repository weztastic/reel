#include "backend.h"

#include <QDir>
#include <QNetworkReply>
#include <QRandomGenerator>
#include <QUrlQuery>
#include <memory>

// After this many videos in a row fail to play, stop and say so rather than
// burning through the whole library.
static constexpr int MaxFailures = 5;

Backend::Backend(const Paths &paths, QObject *parent)
    : QObject(parent),
      m_configPath(paths.config.isEmpty() ? QDir::homePath() + "/.config/reel/config.json" : paths.config),
      m_autostartPath(paths.autostart.isEmpty() ? QDir::homePath() + "/.config/autostart/reel.desktop"
                                                : paths.autostart),
      m_plexTv(paths.plexTv.isEmpty() ? QUrl("https://plex.tv") : paths.plexTv),
      m_config(Config::load(m_configPath)) {
    m_pinPoll.setInterval(2000);
    connect(&m_pinPoll, &QTimer::timeout, this, &Backend::pollPin);
    m_pinExpiry.setSingleShot(true);
    connect(&m_pinExpiry, &QTimer::timeout, this, [this] {
        cancelLink();
        setState("setup", tr("The sign-in code expired. Sign in again."));
    });
    m_retry.setSingleShot(true);
    m_retry.setInterval(10000);
    connect(&m_retry, &QTimer::timeout, this, &Backend::next);

    // Keep the client id from the first run, even before signing in.
    save();
}

bool Backend::autostart() const {
    return Autostart::enabled(m_autostartPath);
}

QVariantList Backend::servers() const {
    QVariantList list;
    for (const auto &server : m_servers)
        list.append(QVariantMap{{"name", server.name}, {"uri", server.uri}, {"local", server.local}});
    return list;
}

QVariantList Backend::libraries() const {
    QVariantList list;
    for (const auto &library : m_available) {
        bool selected = false;
        for (const auto &chosen : m_config.libraries)
            selected |= chosen.key == library.key;
        list.append(QVariantMap{{"key", library.key}, {"title", library.title}, {"type", library.type},
                                {"selected", selected}});
    }
    return list;
}

void Backend::setState(const QString &state, const QString &message) {
    if (state == m_state && message == m_message)
        return;
    m_state = state;
    m_message = message;
    emit stateChanged();
}

void Backend::save() {
    if (!m_config.save(m_configPath))
        setState("error", tr("Couldn't save settings to %1.").arg(m_configPath));
}

QString Backend::serverToken() const {
    return m_config.serverToken.isEmpty() ? m_config.token : m_config.serverToken;
}

QUrl Backend::serverEndpoint(const QString &path, const QList<QPair<QString, QString>> &query) const {
    QUrl url(m_config.serverUrl + path);
    QUrlQuery q;
    q.setQueryItems(query);
    url.setQuery(q);
    return url;
}

// --- Requests ---------------------------------------------------------------

bool Backend::failed(QNetworkReply *reply, bool forPick) {
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (reply->error() == QNetworkReply::NoError)
        return false;

    QString message;
    if (status == 401)
        message = tr("Plex turned down the sign-in. Sign in again in settings.");
    else if (status > 0)
        message = tr("Plex answered with error %1.").arg(status);
    else
        message = tr("Can't reach %1: %2").arg(reply->url().host(), reply->errorString());

    // Right after boot the network or the server may not be up yet, so a pick
    // that can't connect keeps trying instead of giving up.
    if (forPick && status != 401)
        retryLater(message);
    // The server list and library refresh run in the background too; while a
    // video plays or loads, their failures don't interrupt it. A real sign-in
    // problem shows up on the next pick anyway.
    else if (!forPick && (m_state == "playing" || m_state == "loading"))
        qWarning("%s", qPrintable(message));
    else
        setState(status == 401 ? "setup" : "error", message);
    return true;
}

void Backend::get(const QUrl &url, const QString &token, Handler onSuccess, bool forPick,
                  std::function<void()> onFailure) {
    QNetworkReply *reply = m_network.get(Plex::request(url, m_config.clientId, token));
    const int generation = m_generation;
    connect(reply, &QNetworkReply::finished, this, [this, reply, onSuccess, forPick, onFailure, generation] {
        reply->deleteLater();
        // A reply for a pick that has since been replaced says nothing now.
        if (forPick && generation != m_generation)
            return;
        if (!failed(reply, forPick))
            onSuccess(reply->readAll());
        else if (onFailure)
            onFailure();
    });
}

void Backend::post(const QUrl &url, Handler onSuccess) {
    QNetworkReply *reply = m_network.post(Plex::request(url, m_config.clientId), QByteArray());
    connect(reply, &QNetworkReply::finished, this, [this, reply, onSuccess] {
        reply->deleteLater();
        if (!failed(reply, false))
            onSuccess(reply->readAll());
    });
}

// --- Signing in -------------------------------------------------------------

void Backend::startLink() {
    cancelLink();
    // Without strong=true Plex hands out the short code plex.tv/link takes.
    QUrl url = m_plexTv;
    url.setPath("/api/v2/pins");
    post(url, [this](const QByteArray &body) {
        const auto pin = Plex::parsePin(body);
        if (!pin) {
            setState("error", tr("plex.tv sent an unexpected answer."));
            return;
        }
        m_pinId = pin->id;
        m_linkCode = pin->code;
        setState("linking");
        m_pinPoll.start();
        m_pinExpiry.start(15 * 60 * 1000);
    });
}

void Backend::cancelLink() {
    m_pinPoll.stop();
    m_pinExpiry.stop();
    m_pinId = 0;
    if (!m_linkCode.isEmpty()) {
        m_linkCode.clear();
        setState("setup");
    }
}

void Backend::pollPin() {
    if (!m_pinId)
        return;
    QUrl url = m_plexTv;
    url.setPath(QString("/api/v2/pins/%1").arg(m_pinId));
    const qint64 id = m_pinId;
    get(url, {}, [this, id](const QByteArray &body) {
        const auto pin = Plex::parsePin(body);
        if (id != m_pinId || !pin || pin->authToken.isEmpty())
            return;
        m_pinPoll.stop();
        m_pinExpiry.stop();
        m_pinId = 0;
        m_linkCode.clear();
        m_config.token = pin->authToken;
        save();
        emit configChanged();
        setState("setup");
        fetchServers();
    });
}

void Backend::signOut() {
    cancelLink();
    m_config.token.clear();
    m_config.serverToken.clear();
    save();
    m_servers.clear();
    m_source.clear();
    m_title.clear();
    m_subtitle.clear();
    ++m_generation;
    emit configChanged();
    emit serversChanged();
    emit nowPlayingChanged();
    setState("setup");
}

// --- Server and libraries ---------------------------------------------------

void Backend::fetchServers() {
    QUrl url = m_plexTv;
    url.setPath("/api/v2/resources");
    url.setQuery("includeHttps=1");
    get(url, m_config.token, [this](const QByteArray &body) {
        m_servers = Plex::parseServers(body);
        emit serversChanged();
        // With one server and nothing typed yet, there's nothing to choose.
        if (m_config.serverUrl.isEmpty() && m_servers.size() == 1)
            chooseServer(0);
    });
}

void Backend::chooseServer(int index) {
    if (index < 0 || index >= m_servers.size())
        return;
    const auto &server = m_servers[index];
    m_config.serverUrl = server.uri;
    m_config.serverToken = server.token;
    save();
    emit configChanged();
    refreshLibraries();
}

void Backend::setServerUrl(const QString &text) {
    const QString url = Plex::normalizeServerUrl(text);
    if (url == m_config.serverUrl)
        return;
    m_config.serverUrl = url;
    // A token from plex.tv's server list belongs to that server, so a typed
    // address uses the account token unless it's one of the listed servers.
    m_config.serverToken.clear();
    for (const auto &server : m_servers)
        if (server.uri == url)
            m_config.serverToken = server.token;
    save();
    emit configChanged();
    refreshLibraries();
}

void Backend::refreshLibraries() {
    if (!signedIn() || m_config.serverUrl.isEmpty())
        return;
    m_librariesLoading = true;
    emit librariesChanged();
    const QString server = m_config.serverUrl;
    get(serverEndpoint("/library/sections"), serverToken(), [this, server](const QByteArray &body) {
        if (server != m_config.serverUrl)
            return;
        m_available = Plex::parseLibraries(body);
        m_librariesLoading = false;

        // Start with every video library ticked; after that, the picks stand.
        if (!m_config.librariesChosen) {
            m_config.libraries = m_available;
            m_config.librariesChosen = true;
        } else {
            // Keep picks that still exist on this server, with fresh titles.
            QList<Plex::Library> kept;
            for (const auto &library : m_available)
                for (const auto &chosen : m_config.libraries)
                    if (chosen.key == library.key)
                        kept.append(library);
            m_config.libraries = kept;
        }
        save();
        if (m_state == "error")
            setState("setup");
        emit librariesChanged();
        emit configChanged();
    }, false, [this] {
        // A failed listing still has to stop the spinner.
        m_librariesLoading = false;
        emit librariesChanged();
    });
}

void Backend::setLibrarySelected(const QString &key, bool selected) {
    m_config.libraries.removeIf([&](const Plex::Library &library) { return library.key == key; });
    if (selected)
        for (const auto &library : m_available)
            if (library.key == key)
                m_config.libraries.append(library);
    m_config.librariesChosen = true;
    save();
    emit librariesChanged();
    emit configChanged();
}

void Backend::setAutostart(bool enabled) {
    if (!Autostart::setEnabled(m_autostartPath, enabled))
        setState("error", tr("Couldn't change %1.").arg(m_autostartPath));
    emit configChanged();
}

// --- Picking and playing ----------------------------------------------------

void Backend::start() {
    if (signedIn()) {
        fetchServers();
        refreshLibraries();
    }
    if (ready())
        next();
    else
        setState("setup");
}

void Backend::next() {
    m_retry.stop();
    if (!ready()) {
        setState("setup");
        return;
    }
    const int generation = ++m_generation;
    setState("loading");
    countLibraries(generation);
}

// Picking uniformly over every video in the chosen libraries, rather than a
// library first, keeps a small library from being picked as often as a big one.
void Backend::countLibraries(int generation) {
    const auto libraries = m_config.libraries;
    auto totals = std::make_shared<QList<int>>(libraries.size(), -1);
    auto pending = std::make_shared<int>(libraries.size());
    for (int i = 0; i < libraries.size(); ++i) {
        const auto &library = libraries[i];
        const QUrl url = serverEndpoint("/library/sections/" + library.key + "/all",
                                        {{"type", QString::number(Plex::itemType(library.type))},
                                         {"X-Plex-Container-Start", "0"},
                                         {"X-Plex-Container-Size", "0"}});
        get(url, serverToken(), [this, generation, totals, pending, i](const QByteArray &body) {
            if (generation != m_generation)
                return;
            (*totals)[i] = qMax(0, Plex::parseTotal(body));
            if (--*pending == 0)
                pickAt(generation, *totals);
        }, true);
    }
}

void Backend::pickAt(int generation, const QList<int> &totals) {
    qint64 sum = 0;
    for (int total : totals)
        sum += total;
    if (sum == 0) {
        setState("error", tr("The chosen libraries have no videos."));
        return;
    }

    qint64 index = QRandomGenerator::global()->bounded(sum);
    int library = 0;
    while (index >= totals[library])
        index -= totals[library++];

    const auto &chosen = m_config.libraries[library];
    const QUrl url = serverEndpoint("/library/sections/" + chosen.key + "/all",
                                    {{"type", QString::number(Plex::itemType(chosen.type))},
                                     {"X-Plex-Container-Start", QString::number(index)},
                                     {"X-Plex-Container-Size", "1"}});
    get(url, serverToken(), [this, generation](const QByteArray &body) {
        if (generation != m_generation)
            return;
        const auto item = Plex::parseItem(body);
        if (!item) {
            retryLater(tr("Plex sent an empty listing."));
            return;
        }
        if (!item->partKey.isEmpty()) {
            play(*item);
            return;
        }
        // Some listings leave the media out; the item's own metadata has it.
        get(serverEndpoint("/library/metadata/" + item->ratingKey), serverToken(),
            [this, generation](const QByteArray &body) {
                if (generation != m_generation)
                    return;
                const auto full = Plex::parseItem(body);
                if (full && !full->partKey.isEmpty())
                    play(*full);
                else
                    playbackFailed(tr("Plex has no file for this video."));
            }, true);
    }, true);
}

void Backend::play(const Plex::Item &item) {
    // The file itself, played directly; the token rides in the query because
    // the media player can't send headers.
    m_source = serverEndpoint(item.partKey, {{"X-Plex-Token", serverToken()},
                                             {"X-Plex-Client-Identifier", m_config.clientId}});
    if (item.type == "episode") {
        m_title = item.show;
        m_subtitle = item.season >= 0 && item.episode >= 0
                         ? tr("Season %1, episode %2: %3").arg(item.season).arg(item.episode).arg(item.title)
                         : item.title;
    } else {
        m_title = item.title;
        m_subtitle = item.year > 0 ? QString::number(item.year) : QString();
    }
    emit nowPlayingChanged();
    setState("playing");
}

void Backend::playbackStarted() {
    m_failures = 0;
}

void Backend::playbackFailed(const QString &error) {
    if (++m_failures >= MaxFailures) {
        m_failures = 0;
        setState("error", tr("%n videos in a row wouldn't play. The last one said: %1", "", MaxFailures).arg(error));
        return;
    }
    next();
}

void Backend::retryLater(const QString &message) {
    setState("error", tr("%1 Trying again in a moment…").arg(message));
    m_retry.start();
}
