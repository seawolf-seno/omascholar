#pragma once

#include <QJsonArray>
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
// While sharing, the teacher's notes on the paper come back: each on the words
// the teacher highlighted, kept on them as the student writes (NotesMargin.qml
// shows them beside the paper).
//
// Omascholar's own: nothing here is in upstream Omawrite.
class LiveShare : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool sharing READ sharing NOTIFY stateChanged)
    // "off", "joining", "live" or "offline" (sharing, but the last send failed)
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString course READ course NOTIFY stateChanged)
    Q_PROPERTY(QString error READ error NOTIFY stateChanged)
    // The teacher's notes, by where they start: id, start, end (in the paper
    // as it stands), quote, note, t (seconds since 1970) and changed (the
    // student has since rewritten all the noted words).
    Q_PROPERTY(QVariantList notes READ notes NOTIFY notesChanged)

public:
    // Typing is sent once it pauses this long, and at least this often while
    // it doesn't.
    static constexpr int pauseMs = 1000;
    static constexpr int longestWaitMs = 3000;
    static constexpr int retryMs = 5000;
    // How often the teacher's notes are asked for while sharing.
    static constexpr int notesMs = 2000;

    explicit LiveShare(QObject *parent = nullptr);

    bool sharing() const { return m_state == QLatin1String("live") || m_state == QLatin1String("offline"); }
    QString state() const { return m_state; }
    QString course() const { return m_course; }
    QString error() const { return m_error; }
    QVariantList notes() const { return m_notes; }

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

    // The server's answer to "notes for this paper": {"text": the id of the
    // text the positions count in, "notes": [...]}.
    void receiveNotes(const QJsonObject &answer);
    // Names a text as the server does (omascholar-live's Paper.text_id).
    static QString textId(const QString &text);
    // The change from old to new as one [start, old end, start, inserted] op:
    // what a few seconds of typing between two sends comes to.
    static QJsonArray textChange(const QString &before, const QString &after);
    // Where a position is after ops; the server's map_pos.
    static int mapPosition(int pos, const QJsonArray &ops, bool end = false);
    // The notes, positioned in `base`, moved into `text` and sorted.
    static QVariantList placeNotes(const QJsonArray &notes, const QString &base, const QString &text);

signals:
    void stateChanged();
    void notesChanged();

private:
    void setState(const QString &state, const QString &error = QString());
    void send();
    void fetchNotes();
    void clearNotes();
    void placeNotes();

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
    bool m_fetching = false;
    QStringList m_sentTexts;   // the last few texts sent, newest last
    QJsonArray m_rawNotes;     // as the server gave them, positioned in m_notesBase
    QString m_notesBase;
    QString m_notesPaper;
    QVariantList m_notes;
    QTimer m_pause;
    QTimer m_longestWait;
    QTimer m_retry;
    QTimer m_notesTimer;
};
