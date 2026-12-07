// Omascholar's Share with teacher, against the real omascholar-live server.
// Every name here is made up.

#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QTcpServer>
#include <QTemporaryDir>
#include <QtTest>

#include "liveshare.h"

class LiveShareTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName(QStringLiteral("OmascholarTests"));
        QSettings().clear();
        m_script = QFINDTESTDATA("../live/omascholar-live");
        QVERIFY(!m_script.isEmpty());
        QProcess add;
        add.start(QStringLiteral("python3"), {m_script, "--data", m_data.path(), "new-class", "English 10"});
        QVERIFY(add.waitForFinished(10000));
        const QString out = QString::fromUtf8(add.readAllStandardOutput());
        m_code = QRegularExpression(QStringLiteral("students: (\\w+)")).match(out).captured(1);
        m_key = QRegularExpression(QStringLiteral("/teacher/([^/\\s]+)/")).match(out).captured(1);
        QVERIFY2(!m_code.isEmpty() && !m_key.isEmpty(), qPrintable(out));

        QTcpServer probe;
        QVERIFY(probe.listen(QHostAddress::LocalHost));
        m_port = probe.serverPort();
        probe.close();
        startServer();
    }

    void cleanupTestCase() {
        m_server.kill();
        m_server.waitForFinished();
        QSettings().clear();
    }

    void idsAndAddresses() {
        const QString a = LiveShare::paperId("Maya Okafor", "file:///papers/kelp.md", "w1");
        QCOMPARE(a, LiveShare::paperId("Maya Okafor", "file:///papers/kelp.md", "w2"));
        QVERIFY(a != LiveShare::paperId("Maya Okafor", "file:///papers/otters.md", "w1"));
        QVERIFY(LiveShare::paperId("Maya Okafor", "", "w1") != LiveShare::paperId("Maya Okafor", "", "w2"));
        QCOMPARE(LiveShare::endpoint("localhost:8765/", "class/ABC"), QUrl("http://localhost:8765/class/ABC"));
        QCOMPARE(LiveShare::endpoint("https://school.example", "x"), QUrl("https://school.example/x"));
    }

    void aWrongCodeSharesNothing() {
        LiveShare share;
        share.start(server(), "NOPE99", "Maya Okafor");
        QTRY_COMPARE(share.state(), QStringLiteral("off"));
        QVERIFY(!share.error().isEmpty());
        QVERIFY(!share.sharing());
    }

    void theTeacherSeesThePaperAsItIsWritten() {
        LiveShare share;
        share.update("# Kelp\n\nKelp", "kelp.md", "file:///papers/kelp.md");
        share.start(server(), m_code.toLower(), "Maya Okafor");
        QTRY_COMPARE(share.state(), QStringLiteral("live"));
        QCOMPARE(share.course(), QStringLiteral("English 10"));
        QTRY_COMPARE(teacherText("Maya Okafor"), QStringLiteral("# Kelp\n\nKelp"));

        // Typing in a burst goes in a send or two, not one per key.
        QString text = "# Kelp\n\nKelp";
        for (const QString &word : {" forests", " feed", " more", " than", " otters."}) {
            text += word;
            share.update(text, "kelp.md", "file:///papers/kelp.md");
            QTest::qWait(100);
        }
        QTRY_COMPARE_WITH_TIMEOUT(teacherText("Maya Okafor"), text, 5000);
        QVERIFY(historyCount("Maya Okafor") <= 3);
        QCOMPARE(teacherPaper("Maya Okafor").value("title").toString(), QStringLiteral("Kelp"));

        // Nothing goes once sharing stops.
        share.stop();
        share.update(text + " Hidden.", "kelp.md", "file:///papers/kelp.md");
        QTest::qWait(LiveShare::pauseMs + 500);
        QCOMPARE(teacherText("Maya Okafor"), text);

        // The settings come back next time.
        const QVariantMap saved = share.savedSettings();
        QCOMPARE(saved.value("code").toString(), m_code);
        QCOMPARE(saved.value("name").toString(), QStringLiteral("Maya Okafor"));
    }

    void writingWhileTheServerIsDownReachesTheTeacherLater() {
        LiveShare share;
        share.update("Otters.", "otters.md", "file:///papers/otters.md");
        share.start(server(), m_code, "Luis Reyes");
        QTRY_COMPARE(share.state(), QStringLiteral("live"));

        m_server.kill();
        m_server.waitForFinished();
        share.update("Otters eat urchins.", "otters.md", "file:///papers/otters.md");
        QTRY_COMPARE_WITH_TIMEOUT(share.state(), QStringLiteral("offline"), 8000);
        QVERIFY(share.sharing());

        startServer();
        QTRY_COMPARE_WITH_TIMEOUT(share.state(), QStringLiteral("live"), LiveShare::retryMs + 5000);
        QCOMPARE(teacherText("Luis Reyes"), QStringLiteral("Otters eat urchins."));
    }

    // Teacher notes

    void notesFollowTheirWords() {
        // "Kelp feeds otters." with a note on "feeds" (5..10): the server's map_pos rules.
        const QString old = QStringLiteral("Kelp feeds otters.");
        auto moved = [&](const QString &now) {
            const QJsonArray ops = LiveShare::textChange(old, now);
            const int start = LiveShare::mapPosition(5, ops);
            return now.mid(start, qMax(start, LiveShare::mapPosition(10, ops, true)) - start);
        };
        QCOMPARE(moved("Giant kelp feeds otters."), QStringLiteral("feeds"));
        QCOMPARE(moved("Kelp feeds sea otters."), QStringLiteral("feeds"));
        QCOMPARE(moved("Kelp  feeds otters."), QStringLiteral("feeds"));
        QCOMPARE(moved("Kelp feeds, otters."), QStringLiteral("feeds"));
        QCOMPARE(moved("Kelp fed otters."), QStringLiteral("fed"));
        QCOMPARE(moved("Kelp otters."), QString());
        QCOMPARE(LiveShare::textChange(old, old), QJsonArray());
        // Repeated letters at the seam still give one sensible change.
        QCOMPARE(LiveShare::textChange("aaa", "aaaa"), (QJsonArray{QJsonArray{3, 3, 3, "a"}}));

        const QJsonArray notes{QJsonObject{{"id", "n2"}, {"start", 11}, {"end", 17}, {"quote", "otters"}, {"note", "Which?"}, {"t", 0}},
                               QJsonObject{{"id", "n1"}, {"start", 5}, {"end", 10}, {"quote", "feeds"}, {"note", "Verb?"}, {"t", 0}}};
        const QVariantList placed = LiveShare::placeNotes(notes, old, "Kelp otters.");
        QCOMPARE(placed.size(), 2);
        QCOMPARE(placed[0].toMap().value("id").toString(), QStringLiteral("n1"));  // sorted
        QVERIFY(placed[0].toMap().value("changed").toBool());
        QCOMPARE(placed[1].toMap().value("start").toInt(), 5);
        QVERIFY(!placed[1].toMap().value("changed").toBool());
        QCOMPARE(LiveShare::textId("Kelp feeds otters."),
                 QString::fromLatin1(QCryptographicHash::hash("Kelp feeds otters.", QCryptographicHash::Sha1).toHex().left(16)));
    }

    void notesInATextThisWindowDidNotSendAreFoundByTheirWords() {
        LiveShare share;
        share.update("Otters eat urchins. Otters float.", "o.md", "file:///papers/o.md");
        share.receiveNotes(QJsonObject{{"text", "0000000000000000"},
                                       {"notes", QJsonArray{QJsonObject{{"id", "a"}, {"start", 22}, {"end", 28},
                                                                        {"quote", "Otters"}, {"note", "Again?"}, {"t", 0}}}}});
        QCOMPARE(share.notes().size(), 1);
        QCOMPARE(share.notes()[0].toMap().value("start").toInt(), 20);  // the nearer "Otters"
        // Another paper: its notes aren't these.
        share.update("Kelp.", "k.md", "file:///papers/k.md");
        QVERIFY(share.notes().isEmpty());
    }

    void theTeachersNoteReachesTheStudentAndStaysOnItsWords() {
        LiveShare share;
        QSignalSpy changed(&share, &LiveShare::notesChanged);
        QString text = QStringLiteral("Kelp feeds otters 🦦 and urchins.");
        share.update(text, "notes.md", "file:///papers/notes.md");
        share.start(server(), m_code, "Ana Lima");
        QTRY_COMPARE(teacherText("Ana Lima"), text);

        const QString id = teacherPaper("Ana Lima").value("id").toString();
        const int start = text.indexOf("urchins");
        QCOMPARE(post("notes/" + id, QJsonObject{{"start", start}, {"end", start + 7}, {"quote", "urchins"},
                                                 {"note", "Sea urchins? Say which."}}), 201);
        QTRY_COMPARE_WITH_TIMEOUT(share.notes().size(), 1, LiveShare::notesMs + 3000);
        QVariantMap note = share.notes()[0].toMap();
        QCOMPARE(note.value("note").toString(), QStringLiteral("Sea urchins? Say which."));
        QCOMPARE(text.mid(note.value("start").toInt(), 7), QStringLiteral("urchins"));

        // The student writes before the noted words: at once, before the
        // server hears of it, and again once it has.
        text.prepend(QStringLiteral("Giant "));
        share.update(text, "notes.md", "file:///papers/notes.md");
        note = share.notes()[0].toMap();
        QCOMPARE(text.mid(note.value("start").toInt(), note.value("end").toInt() - note.value("start").toInt()),
                 QStringLiteral("urchins"));
        QTRY_COMPARE(teacherText("Ana Lima"), text);
        QTest::qWait(LiveShare::notesMs + 500);
        note = share.notes()[0].toMap();
        QCOMPARE(text.mid(note.value("start").toInt(), note.value("end").toInt() - note.value("start").toInt()),
                 QStringLiteral("urchins"));

        // Stopping sharing takes the notes away.
        share.stop();
        QVERIFY(share.notes().isEmpty());
        QVERIFY(changed.count() >= 2);
    }

private:
    int post(const QString &path, const QJsonObject &body) {
        QNetworkAccessManager network;
        QNetworkRequest request(QUrl(QStringLiteral("http://%1/teacher/%2/%3").arg(server(), m_key, path)));
        request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
        QNetworkReply *reply = network.post(request, QJsonDocument(body).toJson());
        QSignalSpy done(reply, &QNetworkReply::finished);
        done.wait(5000);
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        reply->deleteLater();
        return status;
    }

    QString server() const { return QStringLiteral("127.0.0.1:%1").arg(m_port); }

    void startServer() {
        m_server.start(QStringLiteral("python3"), {m_script, "--data", m_data.path(), "serve",
                                                   "--host", "127.0.0.1", "--port", QString::number(m_port)});
        QVERIFY(m_server.waitForReadyRead(10000));
    }

    QJsonObject get(const QString &path) {
        QNetworkAccessManager network;
        QNetworkReply *reply = network.get(QNetworkRequest(QUrl(QStringLiteral("http://%1/teacher/%2/%3").arg(server(), m_key, path))));
        QSignalSpy done(reply, &QNetworkReply::finished);
        done.wait(5000);
        const QJsonObject body = QJsonDocument::fromJson(reply->readAll()).object();
        reply->deleteLater();
        return body;
    }

    QJsonObject teacherPaper(const QString &student) {
        for (const QJsonValue &paper : get("state").value("papers").toArray()) {
            if (paper.toObject().value("student").toString() == student)
                return paper.toObject();
        }
        return {};
    }

    QString teacherText(const QString &student) { return teacherPaper(student).value("text").toString(); }

    int historyCount(const QString &student) {
        return get("history/" + teacherPaper(student).value("id").toString()).value("events").toArray().size();
    }

    QTemporaryDir m_data;
    QString m_script;
    QString m_code;
    QString m_key;
    quint16 m_port = 0;
    QProcess m_server;
};

QTEST_GUILESS_MAIN(LiveShareTest)
#include "liveshare_tests.moc"
