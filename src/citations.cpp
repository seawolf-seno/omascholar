#include "citations.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

namespace {

// The fields a source keeps; anything else QML hands over is dropped.
const QStringList sourceFields{
    QStringLiteral("type"), QStringLiteral("authors"), QStringLiteral("organization"),
    QStringLiteral("title"), QStringLiteral("container"), QStringLiteral("publisher"),
    QStringLiteral("volume"), QStringLiteral("issue"), QStringLiteral("date"),
    QStringLiteral("pages"), QStringLiteral("url"), QStringLiteral("accessed")};

// A student's list stays short enough to scroll.
constexpr int librarySize = 200;

QString field(const QVariantMap &source, const char *name) {
    return source.value(QLatin1String(name)).toString().simplified();
}

bool endsInStop(const QString &text) {
    return text.endsWith(QLatin1Char('.')) || text.endsWith(QLatin1Char('?'))
        || text.endsWith(QLatin1Char('!'));
}

QString withPeriod(const QString &text) {
    return endsInStop(text) ? text : text + QLatin1Char('.');
}

// A title inside quotation marks takes the period inside them, unless it ends
// in its own question or exclamation mark.
QString quotedTitle(const QString &title) {
    return QLatin1Char('"') + withPeriod(title) + QLatin1Char('"');
}

QString italicTitle(const QString &title) {
    const QString italic = QLatin1Char('*') + title + QLatin1Char('*');
    return endsInStop(title) ? italic : italic + QLatin1Char('.');
}

// MLA leaves the scheme off a web address but keeps a DOI as a doi.org link.
QString location(const QString &url) {
    static const QRegularExpression doi(QStringLiteral("^(?:doi:\\s*)?(10\\.\\S+)$"),
                                        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression scheme(QStringLiteral("^https?://"),
                                           QRegularExpression::CaseInsensitiveOption);
    const auto match = doi.match(url);
    if (match.hasMatch())
        return QStringLiteral("https://doi.org/") + match.captured(1);
    if (url.contains(QStringLiteral("doi.org/")))
        return url;
    QString bare = url;
    bare.remove(scheme);
    while (bare.endsWith(QLatin1Char('/')))
        bare.chop(1);
    return bare;
}

QString pageRange(const QString &pages) {
    if (pages.isEmpty())
        return {};
    static const QRegularExpression range(QStringLiteral("[-–,]"));
    return (pages.contains(range) ? QStringLiteral("pp. ") : QStringLiteral("p. ")) + pages;
}

QString authorsPart(const QList<QPair<QString, QString>> &names) {
    const auto inverted = [](const QPair<QString, QString> &name) {
        return name.first.isEmpty() ? name.second : name.second + QStringLiteral(", ") + name.first;
    };
    const auto natural = [](const QPair<QString, QString> &name) {
        return name.first.isEmpty() ? name.second : name.first + QLatin1Char(' ') + name.second;
    };
    if (names.isEmpty())
        return {};
    if (names.size() == 1)
        return withPeriod(inverted(names.at(0)));
    if (names.size() == 2)
        return withPeriod(inverted(names.at(0)) + QStringLiteral(", and ") + natural(names.at(1)));
    return inverted(names.at(0)) + QStringLiteral(", et al.");
}

// The elements after the title, from the container on, as one sentence.
QString containerPart(const QVariantMap &source) {
    const QString type = field(source, "type");
    const QString container = field(source, "container");
    const QString publisher = field(source, "publisher");
    const QString date = Citations::mlaDate(field(source, "date"));
    const QString url = field(source, "url");
    QStringList elements;
    if (type == QLatin1String("book")) {
        elements << publisher << date;
    } else if (type == QLatin1String("article")) {
        const QString volume = field(source, "volume");
        const QString issue = field(source, "issue");
        if (!container.isEmpty())
            elements << QLatin1Char('*') + container + QLatin1Char('*');
        if (!volume.isEmpty())
            elements << QStringLiteral("vol. ") + volume;
        if (!issue.isEmpty())
            elements << QStringLiteral("no. ") + issue;
        elements << date << pageRange(field(source, "pages"));
    } else {
        if (!container.isEmpty())
            elements << QLatin1Char('*') + container + QLatin1Char('*');
        // A site's publisher is left out when it is the site's own name.
        if (publisher.compare(container, Qt::CaseInsensitive) != 0)
            elements << publisher;
        elements << date;
    }
    if (!url.isEmpty())
        elements << location(url);
    elements.removeAll(QString());
    QString part = elements.isEmpty() ? QString() : withPeriod(elements.join(QStringLiteral(", ")));
    const QString accessed = Citations::mlaDate(field(source, "accessed"));
    if (type == QLatin1String("website") && !accessed.isEmpty())
        part += (part.isEmpty() ? QString() : QStringLiteral(" ")) + QStringLiteral("Accessed ")
            + withPeriod(accessed);
    return part;
}

struct Line {
    int start;
    QString text;
};

QList<Line> linesOf(const QString &document) {
    QList<Line> lines;
    int start = 0;
    while (true) {
        const int end = document.indexOf(QLatin1Char('\n'), start);
        lines.append({start, document.mid(start, end < 0 ? -1 : end - start)});
        if (end < 0)
            break;
        start = end + 1;
    }
    return lines;
}

} // namespace

Citations::Citations(QObject *parent, const QString &libraryPath)
    : QObject(parent),
      m_libraryPath(libraryPath.isEmpty()
                        ? QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
                              + QStringLiteral("/omascholar/sources.json")
                        : libraryPath) {}

QList<QPair<QString, QString>> Citations::authorNames(const QString &authors, bool organization) {
    QList<QPair<QString, QString>> names;
    const QString text = authors.simplified();
    if (text.isEmpty())
        return names;
    if (organization) {
        names.append({QString(), text});
        return names;
    }
    static const QRegularExpression separator(QStringLiteral("\\s*(?:;|&|\\band\\b)\\s*"),
                                              QRegularExpression::CaseInsensitiveOption);
    for (const QString &raw : text.split(separator, Qt::SkipEmptyParts)) {
        const QString name = raw.trimmed();
        if (name.isEmpty())
            continue;
        const int comma = name.indexOf(QLatin1Char(','));
        if (comma >= 0) {
            names.append({name.mid(comma + 1).trimmed(), name.left(comma).trimmed()});
            continue;
        }
        const int space = name.lastIndexOf(QLatin1Char(' '));
        if (space < 0)
            names.append({QString(), name});
        else
            names.append({name.left(space).trimmed(), name.mid(space + 1)});
    }
    return names;
}

QString Citations::entry(const QVariantMap &source) {
    const QString type = field(source, "type");
    const QString title = field(source, "title");
    QStringList parts;
    parts << authorsPart(authorNames(field(source, "authors"),
                                     source.value(QStringLiteral("organization")).toBool()));
    if (!title.isEmpty())
        parts << (type == QLatin1String("book") ? italicTitle(title) : quotedTitle(title));
    parts << containerPart(source);
    parts.removeAll(QString());
    return parts.join(QLatin1Char(' '));
}

QString Citations::inText(const QVariantMap &source, const QString &page) {
    const auto names = authorNames(field(source, "authors"),
                                   source.value(QStringLiteral("organization")).toBool());
    QString who;
    if (names.size() == 1)
        who = names.at(0).second;
    else if (names.size() == 2)
        who = names.at(0).second + QStringLiteral(" and ") + names.at(1).second;
    else if (names.size() > 2)
        who = names.at(0).second + QStringLiteral(" et al.");
    else {
        // No author: the title stands in, without its subtitle.
        QString title = field(source, "title");
        const int colon = title.indexOf(QLatin1Char(':'));
        if (colon > 0)
            title = title.left(colon).trimmed();
        if (!title.isEmpty())
            who = field(source, "type") == QLatin1String("book")
                ? QLatin1Char('*') + title + QLatin1Char('*')
                : QLatin1Char('"') + title + QLatin1Char('"');
    }
    const QString where = page.simplified();
    if (who.isEmpty() && where.isEmpty())
        return {};
    QStringList parts{who, where};
    parts.removeAll(QString());
    return QLatin1Char('(') + parts.join(QLatin1Char(' ')) + QLatin1Char(')');
}

QString Citations::mlaDate(const QDate &date) {
    static const char *months[] = {"Jan.", "Feb.", "Mar.", "Apr.", "May", "June",
                                   "July", "Aug.", "Sept.", "Oct.", "Nov.", "Dec."};
    if (!date.isValid())
        return {};
    return QStringLiteral("%1 %2 %3").arg(date.day()).arg(QLatin1String(months[date.month() - 1])).arg(date.year());
}

QString Citations::mlaDate(const QString &date) {
    static const char *months[] = {"Jan.", "Feb.", "Mar.", "Apr.", "May", "June",
                                   "July", "Aug.", "Sept.", "Oct.", "Nov.", "Dec."};
    const QString text = date.simplified();
    const QDate day = QDate::fromString(text, Qt::ISODate);
    if (day.isValid() && text.size() == 10)
        return mlaDate(day);
    static const QRegularExpression yearMonth(QStringLiteral("^(\\d{4})-(\\d{2})$"));
    const auto match = yearMonth.match(text);
    if (match.hasMatch()) {
        const int month = match.captured(2).toInt();
        if (month >= 1 && month <= 12)
            return QLatin1String(months[month - 1]) + QLatin1Char(' ') + match.captured(1);
    }
    return text;
}

QString Citations::sortKey(const QString &entry) {
    static const QRegularExpression formatting(QStringLiteral("[*_\"“”]"));
    static const QRegularExpression article(QStringLiteral("^(a|an|the)\\s+"));
    QString key = entry;
    key.remove(formatting);
    key = key.trimmed().toLower();
    key.remove(article);
    return key;
}

QVariantMap Citations::insertion(const QString &document, const QString &entry) {
    if (entry.isEmpty())
        return {};
    static const QRegularExpression heading(
        QStringLiteral("^ {0,3}(?:#{1,6}\\s*)?works\\s+cited\\s*:?\\s*#*\\s*$"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression anyHeading(QStringLiteral("^ {0,3}#{1,6}(\\s|$)"));
    const QList<Line> lines = linesOf(document);

    int headingIndex = -1;
    for (int i = 0; i < lines.size(); ++i) {
        if (heading.match(lines.at(i).text).hasMatch()) {
            headingIndex = i;
            break;
        }
    }

    if (headingIndex < 0) {
        QString prefix;
        if (!document.trimmed().isEmpty())
            prefix = document.endsWith(QStringLiteral("\n\n")) ? QString()
                : document.endsWith(QLatin1Char('\n'))        ? QStringLiteral("\n")
                                                                : QStringLiteral("\n\n");
        return {{QStringLiteral("position"), document.size()},
                {QStringLiteral("text"), prefix + QStringLiteral("## Works Cited\n\n") + entry + QLatin1Char('\n')}};
    }

    // The section's entries: paragraphs up to the next heading.
    struct Paragraph {
        int start;
        int end;
        QString text;
    };
    QList<Paragraph> paragraphs;
    bool sectionEnds = false;
    for (int i = headingIndex + 1; i < lines.size(); ++i) {
        const Line &line = lines.at(i);
        if (anyHeading.match(line.text).hasMatch()) {
            sectionEnds = true;
            break;
        }
        if (line.text.trimmed().isEmpty())
            continue;
        const int end = line.start + line.text.size();
        if (!paragraphs.isEmpty() && !lines.at(i - 1).text.trimmed().isEmpty()) {
            paragraphs.last().end = end;
            paragraphs.last().text += QLatin1Char(' ') + line.text.trimmed();
        } else {
            paragraphs.append({line.start, end, line.text.trimmed()});
        }
    }

    const QString key = sortKey(entry);
    for (const Paragraph &paragraph : paragraphs) {
        if (paragraph.text == entry.trimmed())
            return {};
    }
    for (const Paragraph &paragraph : paragraphs) {
        if (sortKey(paragraph.text) > key)
            return {{QStringLiteral("position"), paragraph.start},
                    {QStringLiteral("text"), entry + QStringLiteral("\n\n")}};
    }
    if (!paragraphs.isEmpty())
        return {{QStringLiteral("position"), paragraphs.last().end},
                {QStringLiteral("text"), QStringLiteral("\n\n") + entry}};
    const Line &headingLine = lines.at(headingIndex);
    return {{QStringLiteral("position"), headingLine.start + headingLine.text.size()},
            {QStringLiteral("text"), QStringLiteral("\n\n") + entry
                                          + (sectionEnds ? QStringLiteral("\n") : QString())}};
}

QVariantList Citations::savedSources() const {
    QFile file(m_libraryPath);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(file.readAll()).array().toVariantList();
}

void Citations::saveSource(const QVariantMap &source) {
    QVariantMap kept;
    for (const QString &name : sourceFields) {
        if (source.contains(name))
            kept.insert(name, source.value(name));
    }
    const QString saved = entry(kept);
    if (saved.isEmpty())
        return;
    QVariantList sources{kept};
    for (const QVariant &other : savedSources()) {
        if (entry(other.toMap()) != saved && sources.size() < librarySize)
            sources << other;
    }
    writeLibrary(sources);
}

void Citations::forgetSource(const QVariantMap &source) {
    const QString forgotten = entry(source);
    QVariantList sources;
    for (const QVariant &other : savedSources()) {
        if (entry(other.toMap()) != forgotten)
            sources << other;
    }
    writeLibrary(sources);
}

void Citations::writeLibrary(const QVariantList &sources) {
    QDir().mkpath(QFileInfo(m_libraryPath).absolutePath());
    QSaveFile file(m_libraryPath);
    if (!file.open(QIODevice::WriteOnly))
        return;
    file.write(QJsonDocument(QJsonArray::fromVariantList(sources)).toJson());
    if (file.commit())
        emit savedSourcesChanged();
}
