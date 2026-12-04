#pragma once

#include <QDate>
#include <QObject>
#include <QString>
#include <QVariantMap>
#include <memory>

class QPagedPaintDevice;
class QPaintDevice;
class QTextDocument;

// A student paper laid out the MLA way, for printing or saving as a PDF:
// one-inch margins, Times New Roman 12 point, double-spaced throughout, the
// student's last name and the page number at the top right of every page,
// the four-line heading and a centred title on the first page, paragraphs
// indented half an inch, block quotations set in, and Works Cited on a new
// page with hanging indents.
//
// The paper's title is its first "# " heading, if it has one.
//
// Omascholar's own: nothing here is in upstream Omawrite.
class MlaPaper : public QObject {
    Q_OBJECT

public:
    struct Heading {
        QString name;
        QString teacher;
        QString course;
        QString date;
        QString title;
    };

    explicit MlaPaper(QObject *parent = nullptr);

    // The heading the student used last, the date today and the paper's own
    // title, for the print dialog to start from.
    Q_INVOKABLE QVariantMap headingFor(const QString &markdown) const;
    // Asks for a printer (or a PDF file) and prints; remembers the heading.
    Q_INVOKABLE void print(const QString &markdown, const QVariantMap &heading);

    static QString titleOf(const QString &markdown);
    static QString withoutTitle(const QString &markdown);
    static QString lastName(const QString &name);
    // "3 December 2026": MLA writes the heading's date out in full.
    static QString headingDate(const QDate &date);

    // The paper laid out for `device`, a page at a time. `device` sets the
    // resolution; pages are US Letter.
    static std::unique_ptr<QTextDocument> layout(const QString &markdown, const Heading &heading,
                                                 QPaintDevice *device);
    // Paints every page with its running head onto `device`, whose pages must
    // already be Letter with full-page painting. Returns the page count.
    static int paint(QTextDocument *paper, const Heading &heading, QPagedPaintDevice *device);
};
