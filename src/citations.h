#pragma once

#include <QDate>
#include <QObject>
#include <QPair>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

// MLA 9 citations for student papers: a source's Works Cited entry and its
// in-text citation, where the entry goes in the paper, and the student's own
// list of sources, kept between papers.
//
// A source is a map, so QML can hand one over as a plain object:
//   type          "book", "website" or "article"
//   authors       "Maya Okafor; Luis Reyes", or "Okafor, Maya; Reyes, Luis"
//   organization  true when the author is a group, kept whole
//   title, container (the website or journal), publisher, volume, issue,
//   date, pages (an article's range), url, accessed
//
// Omascholar's own: nothing here is in upstream Omawrite.
class Citations : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList savedSources READ savedSources NOTIFY savedSourcesChanged)

public:
    // The library defaults to ~/.local/share/omascholar/sources.json.
    explicit Citations(QObject *parent = nullptr, const QString &libraryPath = QString());

    Q_INVOKABLE QString worksCitedEntry(const QVariantMap &source) const { return entry(source); }
    Q_INVOKABLE QString inTextCitation(const QVariantMap &source, const QString &page) const {
        return inText(source, page);
    }
    // Where the source's entry goes in `document`, as {position, text}, or an
    // empty map when the entry is already listed.
    Q_INVOKABLE QVariantMap worksCitedInsertion(const QString &document,
                                                const QVariantMap &source) const {
        return insertion(document, entry(source));
    }
    Q_INVOKABLE QString today() const { return mlaDate(QDate::currentDate()); }

    QVariantList savedSources() const;
    // Newest first; a source already in the list moves to the top.
    Q_INVOKABLE void saveSource(const QVariantMap &source);
    Q_INVOKABLE void forgetSource(const QVariantMap &source);

    static QString entry(const QVariantMap &source);
    static QString inText(const QVariantMap &source, const QString &page);
    static QVariantMap insertion(const QString &document, const QString &entry);
    // "2024-03-12" becomes "12 Mar. 2024" and "2024-03" "Mar. 2024"; any other
    // text is kept as the student wrote it.
    static QString mlaDate(const QString &date);
    static QString mlaDate(const QDate &date);
    // Each author as {first, last}; an organization is all `last`.
    static QList<QPair<QString, QString>> authorNames(const QString &authors, bool organization);
    // How MLA alphabetizes an entry: no formatting, and no leading A, An or The.
    static QString sortKey(const QString &entry);

signals:
    void savedSourcesChanged();

private:
    void writeLibrary(const QVariantList &sources);

    QString m_libraryPath;
};
