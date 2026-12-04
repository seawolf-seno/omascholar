#pragma once

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>

class QNetworkAccessManager;

// Share with teacher: while it is on, the paper goes to the class's
// omascholar-live server a moment after the student types, so the teacher can
// watch it being written and replay it later. The student turns it on with a
// class code and always sees that it is on (Main.qml's footer notice).
//
// Omascholar's own: nothing here is in upstream Omawrite.
class LiveShare : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool sharing READ sharing NOTIFY stateChanged)
    // "off", "joining", "live" or "offline" (sharing, but the last send failed)
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString course READ course NOTIFY stateChanged)
    Q_PROPERTY(QString error READ error NOTIFY stateChanged)

public:
    // Typing is sent once it pauses this long, and at least this often while
    // it doesn't.
    static constexpr int pauseMs = 1000;
    static constexpr int longestWaitMs = 3000;
    static constexpr int retryMs = 5000;

    explicit LiveShare(QObject *parent = nullptr);

    bool sharing() const { return m_state == QLatin1String("live") || m_state == QLatin1String("offline"); }
    QString state() const { return m_state; }
    QString course() const { return m_course; }
    QString error() const { return m_error; }

    // The server, class code and name used last.
    Q_INVOKABLE QVariantMap savedSettings() const;
    // Checks the class code with the server; sharing starts when it answers.
    Q_INVOKABLE void start(const QString &server, const QString &code, const QString &name);
    Q_INVOKABLE void stop();
    // The paper as it stands. `fileKey` is the saved file's address, or empty
    // for an untitled draft, which keeps this window's own id.
    Q_INVOKABLE void update(const QString &text, const QString &fileName, const QString &fileKey);

    // A paper's id for the server: the same for the same student and file.
    static QString paperId(const QString &name, const QString &fileKey, const QString &windowId);
    static QJsonObject payload(const QString &paper, const QString &name, const QString &title,
                               const QString &text);
    static QUrl endpoint(const QString &server, const QString &path);

signals:
    void stateChanged();

private:
    void setState(const QString &state, const QString &error = QString());
    void send();

    QNetworkAccessManager *m_network;
    QString m_state = QStringLiteral("off");
    QString m_course;
    QString m_error;
    QString m_server;
    QString m_code;
    QString m_name;
    QString m_windowId;
    QString m_text;
    QString m_title;
    QString m_fileKey;
    bool m_pending = false;
    bool m_sending = false;
    QTimer m_pause;
    QTimer m_longestWait;
    QTimer m_retry;
};
