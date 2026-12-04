// Omascholar's Share with teacher, against the real omascholar-live server.
// Every name here is made up.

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

private:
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
