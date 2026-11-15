#include <QDir>
#include <QFile>
#include <QHash>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "config.h"
#include "plex.h"
#include "theme.h"
#include "translator.h"
#include "fixtures.h"

// Answers like plex.tv and a Plex server at once, by path, and records what
// was asked for so tests can check tokens and paging.
class FakePlex : public QObject {
    Q_OBJECT
public:
    QHash<QString, QByteArray> routes;  // "GET /path" or "GET /path?query" -> JSON body
    QStringList requests;               // "GET /path?query token"

    FakePlex() {
        server.listen(QHostAddress::LocalHost);
        connect(&server, &QTcpServer::newConnection, this, [this] {
            while (auto *socket = server.nextPendingConnection())
                connect(socket, &QTcpSocket::readyRead, this, [this, socket] { answer(socket); });
        });
    }
    QString url() const { return QString("http://127.0.0.1:%1").arg(server.serverPort()); }

private:
    void answer(QTcpSocket *socket) {
        const QString request = QString::fromUtf8(socket->readAll());
        const QStringList lines = request.split("\r\n");
        const QStringList first = lines.value(0).split(' ');
        const QString method = first.value(0), target = first.value(1);
        QString token;
        for (const auto &line : lines)
            if (line.startsWith("X-Plex-Token:", Qt::CaseInsensitive))
                token = line.section(':', 1).trimmed();
        requests.append(method + " " + target + " " + token);

        QByteArray body = routes.value(method + " " + target);
        if (body.isNull())
            body = routes.value(method + " " + target.section('?', 0, 0));
        const QByteArray status = body.isNull() ? "404 Not Found" : "200 OK";
        socket->write("HTTP/1.1 " + status + "\r\nContent-Type: application/json\r\nContent-Length: " +
                      QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
        socket->disconnectFromHost();
    }
    QTcpServer server;
};

class ReelTests : public QObject {
    Q_OBJECT

private slots:
    void normalizesServerAddresses()
    {
        QCOMPARE(Plex::normalizeServerUrl("192.168.1.20"), QString("http://192.168.1.20:32400"));
        QCOMPARE(Plex::normalizeServerUrl(" nas.local:8080/ "), QString("http://nas.local:8080"));
        QCOMPARE(Plex::normalizeServerUrl("https://plex.example.com/"), QString("https://plex.example.com"));
        QCOMPARE(Plex::normalizeServerUrl(""), QString());
    }

    void keepsOnlyVideoLibraries()
    {
        const auto libraries = Plex::parseLibraries(fixture0);
        QCOMPARE(libraries.size(), 2);
        QCOMPARE(libraries[1].key, QString("2"));
        QCOMPARE(libraries[1].type, QString("show"));
    }

    void picksTheBestServerConnection()
    {
        const auto servers = Plex::parseServers(fixture1);
        QCOMPARE(servers.size(), 1);
        QCOMPARE(servers[0].name, QString("Den"));
        QCOMPARE(servers[0].uri, QString("http://192.168.1.20:32400"));
        QCOMPARE(servers[0].token, QString("abc"));
        QVERIFY(servers[0].local);
    }

    void readsAnEpisode()
    {
        const auto item = Plex::parseItem(fixture2);
        QVERIFY(item);
        QCOMPARE(item->show, QString("Show"));
        QCOMPARE(item->season, 1);
        QCOMPARE(item->episode, 2);
        QCOMPARE(item->partKey, QString("/library/parts/9/1/file.mkv"));
        QCOMPARE(Plex::parseTotal(fixture3), 40);
        QCOMPARE(Plex::parseTotal("not json"), -1);
    }

    void configIsPrivateAndRoundTrips()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("reel/config.json");
        Config config = Config::load(path);
        QVERIFY(!config.clientId.isEmpty());
        config.token = "secret";
        config.libraries = {{"1", "Movies", "movie"}};
        config.librariesChosen = true;
        QVERIFY(config.save(path));
        QCOMPARE(QFile::permissions(path) & (QFile::ReadGroup | QFile::ReadOther), QFileDevice::Permissions());

        const Config loaded = Config::load(path);
        QCOMPARE(loaded.clientId, config.clientId);
        QCOMPARE(loaded.token, QString("secret"));
        QCOMPARE(loaded.libraries.size(), 1);
        QVERIFY(loaded.librariesChosen);
    }

    void autostartEntryComesAndGoes()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("autostart/reel.desktop");
        QVERIFY(!Autostart::enabled(path));
        QVERIFY(Autostart::setEnabled(path, true));
        QVERIFY(Autostart::enabled(path));
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(file.readAll().contains("Exec=reel --autostart"));
        file.close();
        QVERIFY(Autostart::setEnabled(path, false));
        QVERIFY(!QFile::exists(path));
    }

    void signsInAndPlaysARandomEpisode()
    {
        QTemporaryDir dir;
        FakePlex plex;
        plex.routes["POST /api/v2/pins"] = fixture4;
        plex.routes["GET /api/v2/pins/7"] = fixture5;
        plex.routes["GET /api/v2/resources"] = QString(fixture6).arg(plex.url()).toUtf8();
        plex.routes["GET /library/sections"] = fixture7;
        // The movie library is empty, so the only video is the one episode.
        plex.routes["GET /library/sections/1/all?type=1&X-Plex-Container-Start=0&X-Plex-Container-Size=0"] =
            fixture8;
        plex.routes["GET /library/sections/2/all?type=4&X-Plex-Container-Start=0&X-Plex-Container-Size=0"] =
            fixture9;
        plex.routes["GET /library/sections/2/all?type=4&X-Plex-Container-Start=0&X-Plex-Container-Size=1"] =
            fixture10;
        plex.routes["GET /library/metadata/55"] = fixture11;

        Backend backend({dir.filePath("config.json"), dir.filePath("reel.desktop"), QUrl(plex.url())});
        backend.start();
        QCOMPARE(backend.state(), QString("setup"));

        backend.startLink();
        QTRY_COMPARE(backend.linkCode(), QString("ABCD"));
        QCOMPARE(backend.state(), QString("linking"));
        QTRY_VERIFY_WITH_TIMEOUT(backend.ready(), 10000);
        QCOMPARE(backend.serverUrl(), plex.url());
        QCOMPARE(backend.libraries().size(), 2);

        backend.next();
        QTRY_COMPARE(backend.state(), QString("playing"));
        QCOMPARE(backend.title(), QString("Show"));
        QCOMPARE(backend.subtitle(), QString("Season 1, episode 1: Pilot"));
        QVERIFY(backend.source().toString().startsWith(plex.url() + "/library/parts/9/file.mkv?"));
        QVERIFY(backend.source().query().contains("X-Plex-Token=server-token"));
        // The server's own token goes to the server, never the account token.
        for (const auto &request : plex.requests)
            if (request.contains("/library/"))
                QVERIFY2(request.endsWith(" server-token"), qPrintable(request));
    }

    void keepsTryingWhenTheServerIsDown()
    {
        QTemporaryDir dir;
        Config config = Config::load(dir.filePath("config.json"));
        config.token = "t";
        config.serverUrl = "http://127.0.0.1:1";
        config.libraries = {{"1", "Movies", "movie"}};
        config.librariesChosen = true;
        QVERIFY(config.save(dir.filePath("config.json")));

        Backend backend({dir.filePath("config.json"), dir.filePath("reel.desktop"), QUrl("http://127.0.0.1:1")});
        backend.next();
        QTRY_COMPARE(backend.state(), QString("error"));
        QVERIFY(backend.message().contains("Trying again"));
    }

    void givesUpAfterRepeatedPlaybackFailures()
    {
        QTemporaryDir dir;
        Backend backend({dir.filePath("config.json"), dir.filePath("reel.desktop"), QUrl("http://127.0.0.1:1")});
        for (int i = 0; i < 5; ++i)
            backend.playbackFailed("bad codec");
        QCOMPARE(backend.state(), QString("error"));
        QVERIFY(backend.message().contains("bad codec"));
    }

    void themeFallsBack()
    {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QString("black"));
    }

    void themeReadsAccent()
    {
        QTemporaryDir dir;
        QDir(dir.path()).mkpath("theme");
        QFile colors(dir.path() + "/theme/colors.toml");
        QVERIFY(colors.open(QIODevice::WriteOnly));
        colors.write("accent = \"#112233\"\n");
        colors.close();

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#112233"));
        QCOMPARE(theme.accentForeground(), QString("white"));
    }

    void themeFollowsHyprlandRounding()
    {
        QTemporaryDir dir;
        const QString response = dir.filePath("response.json"), command = dir.filePath("hyprctl");
        auto write = [](const QString &path, const QByteArray &data) {
            QFile file(path);
            return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
        };
        QVERIFY(write(command, "#!/bin/sh\ncat '" + response.toUtf8() + "'\n"));
        QVERIFY(QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        QVERIFY(write(response, "{\"int\":0}"));

        Theme theme(dir.path(), nullptr, command);
        QCOMPARE(theme.radius(), 0);
        QVERIFY(write(response, "{\"int\":6}"));
        QTRY_COMPARE(theme.radius(), 6);
    }

    void translatorFallsBackToEnglish()
    {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile()
    {
        QTemporaryDir dir;
        write(dir.path() + "/language", "pt-BR\n");
        write(dir.path() + "/pt.json", fixture12);
        write(dir.path() + "/pt-BR.json", fixture13);

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorPicksPluralForms()
    {
        QTemporaryDir dir;
        write(dir.path() + "/language", "ru\n");
        write(dir.path() + "/en.json", fixture14);
        write(dir.path() + "/ru.json", fixture15);

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        QCOMPARE(Translator::pluralCategory("ar", 11), QString("many"));
        QCOMPARE(Translator::pluralCategory("ja", 1), QString("other"));
    }


private:
    static void write(const QString &path, const QByteArray &contents)
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(contents);
    }
};

QTEST_MAIN(ReelTests)
#include "reel_tests.moc"
