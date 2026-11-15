#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <functional>

#include "config.h"

class QNetworkReply;

// Signs in to Plex, remembers the server and libraries, and picks the random
// video. QML plays whatever `source` points at and reports back how it went.
class Backend : public QObject {
    Q_OBJECT
    // "setup" (needs settings), "linking", "loading", "playing", or "error".
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString message READ message NOTIFY stateChanged)
    Q_PROPERTY(QString linkCode READ linkCode NOTIFY stateChanged)
    Q_PROPERTY(bool signedIn READ signedIn NOTIFY configChanged)
    Q_PROPERTY(bool ready READ ready NOTIFY configChanged)
    Q_PROPERTY(bool autostart READ autostart NOTIFY configChanged)
    Q_PROPERTY(QString serverUrl READ serverUrl NOTIFY configChanged)
    Q_PROPERTY(QVariantList servers READ servers NOTIFY serversChanged)
    Q_PROPERTY(QVariantList libraries READ libraries NOTIFY librariesChanged)
    Q_PROPERTY(bool librariesLoading READ librariesLoading NOTIFY librariesChanged)
    Q_PROPERTY(QUrl source READ source NOTIFY nowPlayingChanged)
    Q_PROPERTY(QString title READ title NOTIFY nowPlayingChanged)
    Q_PROPERTY(QString subtitle READ subtitle NOTIFY nowPlayingChanged)

public:
    struct Paths {
        QString config;     // defaults to ~/.config/reel/config.json
        QString autostart;  // defaults to ~/.config/autostart/reel.desktop
        QUrl plexTv;        // defaults to https://plex.tv
    };

    explicit Backend(const Paths &paths = {}, QObject *parent = nullptr);

    QString state() const { return m_state; }
    QString message() const { return m_message; }
    QString linkCode() const { return m_linkCode; }
    bool signedIn() const { return !m_config.token.isEmpty(); }
    bool ready() const { return signedIn() && !m_config.serverUrl.isEmpty() && !m_config.libraries.isEmpty(); }
    bool autostart() const;
    QString serverUrl() const { return m_config.serverUrl; }
    QVariantList servers() const;
    QVariantList libraries() const;
    bool librariesLoading() const { return m_librariesLoading; }
    QUrl source() const { return m_source; }
    QString title() const { return m_title; }
    QString subtitle() const { return m_subtitle; }

    // Plays something when everything is set up, and asks for setup otherwise.
    Q_INVOKABLE void start();
    Q_INVOKABLE void next();

    Q_INVOKABLE void startLink();
    Q_INVOKABLE void cancelLink();
    Q_INVOKABLE void signOut();
    Q_INVOKABLE void chooseServer(int index);
    Q_INVOKABLE void setServerUrl(const QString &url);
    Q_INVOKABLE void refreshLibraries();
    Q_INVOKABLE void setLibrarySelected(const QString &key, bool selected);
    Q_INVOKABLE void setAutostart(bool enabled);

    // QML reports what the player did with `source`.
    Q_INVOKABLE void playbackStarted();
    Q_INVOKABLE void playbackFailed(const QString &error);

signals:
    void stateChanged();
    void configChanged();
    void serversChanged();
    void librariesChanged();
    void nowPlayingChanged();

private:
    using Handler = std::function<void(const QByteArray &body)>;

    void get(const QUrl &url, const QString &token, Handler onSuccess, bool forPick = false,
             std::function<void()> onFailure = {});
    void post(const QUrl &url, Handler onSuccess);
    bool failed(QNetworkReply *reply, bool forPick);
    void setState(const QString &state, const QString &message = {});
    void save();
    void pollPin();
    void fetchServers();
    void countLibraries(int generation);
    void pickAt(int generation, const QList<int> &totals);
    void play(const Plex::Item &item);
    void retryLater(const QString &message);
    QString serverToken() const;
    QUrl serverEndpoint(const QString &path, const QList<QPair<QString, QString>> &query = {}) const;

    QString m_configPath, m_autostartPath;
    QUrl m_plexTv;
    Config m_config;
    QNetworkAccessManager m_network;

    QString m_state = "setup", m_message, m_linkCode;
    qint64 m_pinId = 0;
    QTimer m_pinPoll, m_pinExpiry, m_retry;

    QList<Plex::Server> m_servers;
    QList<Plex::Library> m_available;
    bool m_librariesLoading = false;

    // Bumped by every new pick, so replies for an older one are ignored.
    int m_generation = 0;
    int m_failures = 0;
    QUrl m_source;
    QString m_title, m_subtitle;
};
