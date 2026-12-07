#include "liveshare.h"

#include "mlapaper.h"

#include <QCryptographicHash>
#include <algorithm>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QUuid>

namespace {
const char *serverKey = "live/server";
const char *codeKey = "live/code";
const char *nameKey = "live/name";
constexpr int requestTimeoutMs = 5000;
constexpr int sentTextsKept = 8;

// Where `quote` is in `text`, nearest `near`, or -1.
int nearest(const QString &text, const QString &quote, int near) {
    if (quote.isEmpty())
        return -1;
    int best = -1;
    for (int at = text.indexOf(quote); at >= 0; at = text.indexOf(quote, at + 1)) {
        if (best < 0 || qAbs(at - near) < qAbs(best - near))
            best = at;
    }
    return best;
}
} // namespace

LiveShare::LiveShare(QObject *parent)
    : QObject(parent),
      m_network(new QNetworkAccessManager(this)),
      m_windowId(QUuid::createUuid().toString(QUuid::Id128)) {
    for (QTimer *timer : {&m_pause, &m_longestWait, &m_retry})
        timer->setSingleShot(true);
    m_pause.setInterval(pauseMs);
    m_longestWait.setInterval(longestWaitMs);
    m_retry.setInterval(retryMs);
    connect(&m_pause, &QTimer::timeout, this, &LiveShare::send);
    connect(&m_longestWait, &QTimer::timeout, this, &LiveShare::send);
    connect(&m_retry, &QTimer::timeout, this, [this] {
        m_pending = true;
        send();
    });
    m_notesTimer.setInterval(notesMs);
    connect(&m_notesTimer, &QTimer::timeout, this, &LiveShare::fetchNotes);
}

QVariantMap LiveShare::savedSettings() const {
    const QSettings settings;
    QString name = settings.value(QLatin1String(nameKey)).toString();
    if (name.isEmpty())
        name = settings.value(QStringLiteral("mla/name")).toString();
    return {{QStringLiteral("server"), settings.value(QLatin1String(serverKey)).toString()},
            {QStringLiteral("code"), settings.value(QLatin1String(codeKey)).toString()},
            {QStringLiteral("name"), name}};
}

QUrl LiveShare::endpoint(const QString &server, const QString &path) {
    QString base = server.trimmed();
    if (!base.contains(QStringLiteral("://")))
        base.prepend(QStringLiteral("http://"));
    while (base.endsWith(QLatin1Char('/')))
        base.chop(1);
    return QUrl(base + QLatin1Char('/') + path);
}

QString LiveShare::paperId(const QString &name, const QString &fileKey, const QString &windowId) {
    const QString key = name.simplified() + QLatin1Char('\n')
        + (fileKey.isEmpty() ? windowId : fileKey);
    return QString::fromLatin1(
        QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Sha1).toHex().left(24));
}

QJsonObject LiveShare::payload(const QString &paper, const QString &name, const QString &title,
                               const QString &text) {
    return {{QStringLiteral("paper"), paper},
            {QStringLiteral("student"), name},
            {QStringLiteral("title"), title},
            {QStringLiteral("text"), text}};
}

void LiveShare::setState(const QString &state, const QString &error) {
    if (state == m_state && error == m_error)
        return;
    m_state = state;
    m_error = error;
    emit stateChanged();
}

void LiveShare::start(const QString &server, const QString &code, const QString &name) {
    m_server = server.trimmed();
    m_code = code.trimmed().toUpper();
    m_name = name.simplified();
    if (m_server.isEmpty() || m_code.isEmpty() || m_name.isEmpty()) {
        setState(QStringLiteral("off"), tr("Fill in the class server, class code and your name."));
        return;
    }
    setState(QStringLiteral("joining"));
    QNetworkRequest request(endpoint(m_server, QStringLiteral("class/") + m_code));
    request.setTransferTimeout(requestTimeoutMs);
    QNetworkReply *reply = m_network->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (m_state != QLatin1String("joining"))
            return;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 404) {
            setState(QStringLiteral("off"), tr("That class code wasn't found."));
            return;
        }
        if (reply->error() != QNetworkReply::NoError) {
            setState(QStringLiteral("off"), tr("Couldn't reach the class server."));
            return;
        }
        m_course = QJsonDocument::fromJson(reply->readAll()).object().value(QStringLiteral("course")).toString();
        QSettings settings;
        settings.setValue(QLatin1String(serverKey), m_server);
        settings.setValue(QLatin1String(codeKey), m_code);
        settings.setValue(QLatin1String(nameKey), m_name);
        setState(QStringLiteral("live"));
        m_pending = true;
        send();
        m_notesTimer.start();
    });
}

void LiveShare::stop() {
    m_pause.stop();
    m_longestWait.stop();
    m_retry.stop();
    m_notesTimer.stop();
    m_pending = false;
    setState(QStringLiteral("off"));
    clearNotes();
}

void LiveShare::update(const QString &text, const QString &fileName, const QString &fileKey) {
    m_text = text;
    const QString title = MlaPaper::titleOf(text);
    m_title = title.isEmpty() ? fileName : title;
    if (fileKey != m_fileKey)
        clearNotes();  // another paper: its notes aren't these
    m_fileKey = fileKey;
    if (!m_rawNotes.isEmpty())
        placeNotes();
    if (!sharing())
        return;
    m_pending = true;
    m_pause.start();
    if (!m_longestWait.isActive())
        m_longestWait.start();
}

void LiveShare::send() {
    if (!sharing() || !m_pending || m_sending)
        return;
    m_pause.stop();
    m_longestWait.stop();
    m_pending = false;
    m_sending = true;

    QNetworkRequest request(endpoint(m_server, QStringLiteral("share/") + m_code));
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    request.setTransferTimeout(requestTimeoutMs);
    const QByteArray body = QJsonDocument(
        payload(paperId(m_name, m_fileKey, m_windowId), m_name, m_title, m_text)).toJson(QJsonDocument::Compact);
    // The server may answer notes against this text as soon as it arrives.
    m_sentTexts.removeAll(m_text);
    m_sentTexts.append(m_text);
    while (m_sentTexts.size() > sentTextsKept)
        m_sentTexts.removeFirst();
    QNetworkReply *reply = m_network->post(request, body);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        m_sending = false;
        if (!sharing())
            return;
        if (reply->error() != QNetworkReply::NoError) {
            // Kept and sent again: nothing the student wrote is lost to the teacher.
            m_pending = true;
            setState(QStringLiteral("offline"));
            m_retry.start();
            return;
        }
        setState(QStringLiteral("live"));
        if (m_pending)
            send();
    });
}

// Omascholar: the teacher's notes.

QString LiveShare::textId(const QString &text) {
    return QString::fromLatin1(
        QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Sha1).toHex().left(16));
}

QJsonArray LiveShare::textChange(const QString &before, const QString &after) {
    if (before == after)
        return {};
    const int shorter = qMin(before.size(), after.size());
    int prefix = 0;
    while (prefix < shorter && before.at(prefix) == after.at(prefix))
        ++prefix;
    int suffix = 0;
    while (suffix < shorter - prefix
           && before.at(before.size() - 1 - suffix) == after.at(after.size() - 1 - suffix))
        ++suffix;
    return {QJsonArray{prefix, int(before.size()) - suffix, prefix,
                       after.mid(prefix, after.size() - suffix - prefix)}};
}

int LiveShare::mapPosition(int pos, const QJsonArray &ops, bool end) {
    // Ops come sorted by start, as the server's and textChange's are.
    int shift = 0;
    for (const QJsonValue &value : ops) {
        const QJsonArray op = value.toArray();
        const int start = op.at(0).toInt(), stop = op.at(1).toInt(), newStart = op.at(2).toInt();
        const int inserted = op.at(3).toString().size();
        if (start == stop && start == pos) {
            if (end)
                break;
            shift += inserted;
        } else if (stop <= pos) {
            shift += inserted - (stop - start);
        } else if (start < pos) {
            return newStart + (end ? inserted : 0);
        } else {
            break;
        }
    }
    return pos + shift;
}

QVariantList LiveShare::placeNotes(const QJsonArray &notes, const QString &base, const QString &text) {
    const QJsonArray ops = textChange(base, text);
    QVariantList placed;
    for (const QJsonValue &value : notes) {
        QVariantMap note = value.toObject().toVariantMap();
        const int start = qBound(0, mapPosition(note.value(QStringLiteral("start")).toInt(), ops), int(text.size()));
        const int end = qBound(start, mapPosition(note.value(QStringLiteral("end")).toInt(), ops, true), int(text.size()));
        note.insert(QStringLiteral("start"), start);
        note.insert(QStringLiteral("end"), end);
        note.insert(QStringLiteral("changed"), end <= start);
        placed.append(note);
    }
    std::stable_sort(placed.begin(), placed.end(), [](const QVariant &a, const QVariant &b) {
        const QVariantMap x = a.toMap(), y = b.toMap();
        const int xs = x.value(QStringLiteral("start")).toInt(), ys = y.value(QStringLiteral("start")).toInt();
        return xs != ys ? xs < ys : x.value(QStringLiteral("end")).toInt() < y.value(QStringLiteral("end")).toInt();
    });
    return placed;
}

void LiveShare::receiveNotes(const QJsonObject &answer) {
    QJsonArray notes = answer.value(QStringLiteral("notes")).toArray();
    const QString id = answer.value(QStringLiteral("text")).toString();
    QString base;
    bool known = false;
    for (auto it = m_sentTexts.crbegin(); it != m_sentTexts.crend() && !known; ++it) {
        if (textId(*it) == id) {
            base = *it;
            known = true;
        }
    }
    if (!known && textId(m_text) == id) {
        base = m_text;
        known = true;
    }
    if (!known) {
        // Counted in a text this window didn't send (say, before it opened):
        // find each note's words in the paper as it stands.
        for (int i = 0; i < notes.size(); ++i) {
            QJsonObject note = notes.at(i).toObject();
            const QString quote = note.value(QStringLiteral("quote")).toString();
            const int at = nearest(m_text, quote, note.value(QStringLiteral("start")).toInt());
            const int start = at >= 0 ? at : qBound(0, note.value(QStringLiteral("start")).toInt(), int(m_text.size()));
            note.insert(QStringLiteral("start"), start);
            note.insert(QStringLiteral("end"), at >= 0 ? start + int(quote.size()) : start);
            notes.replace(i, note);
        }
        base = m_text;
    }
    m_rawNotes = notes;
    m_notesBase = base;
    placeNotes();
}

void LiveShare::placeNotes() {
    const QVariantList placed = placeNotes(m_rawNotes, m_notesBase, m_text);
    if (placed == m_notes)
        return;
    m_notes = placed;
    emit notesChanged();
}

void LiveShare::clearNotes() {
    m_rawNotes = {};
    m_notesBase.clear();
    m_sentTexts.clear();
    if (m_notes.isEmpty())
        return;
    m_notes.clear();
    emit notesChanged();
}

void LiveShare::fetchNotes() {
    if (!sharing() || m_fetching)
        return;
    m_fetching = true;
    const QString paper = paperId(m_name, m_fileKey, m_windowId);
    QNetworkRequest request(endpoint(m_server, QStringLiteral("notes/%1/%2").arg(m_code, paper)));
    request.setTransferTimeout(requestTimeoutMs);
    QNetworkReply *reply = m_network->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, paper] {
        reply->deleteLater();
        m_fetching = false;
        // Stopped, or another paper opened, while the answer was on its way.
        if (!sharing() || reply->error() != QNetworkReply::NoError
            || paper != paperId(m_name, m_fileKey, m_windowId))
            return;
        receiveNotes(QJsonDocument::fromJson(reply->readAll()).object());
    });
}
