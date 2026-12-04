#include "liveshare.h"

#include "mlapaper.h"

#include <QCryptographicHash>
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
    });
}

void LiveShare::stop() {
    m_pause.stop();
    m_longestWait.stop();
    m_retry.stop();
    m_pending = false;
    setState(QStringLiteral("off"));
}

void LiveShare::update(const QString &text, const QString &fileName, const QString &fileKey) {
    m_text = text;
    const QString title = MlaPaper::titleOf(text);
    m_title = title.isEmpty() ? fileName : title;
    m_fileKey = fileKey;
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
