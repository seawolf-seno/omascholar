#include "mlapaper.h"

#include <QAbstractTextDocumentLayout>
#include <QGuiApplication>
#include <QLocale>
#include <QPagedPaintDevice>
#include <QPainter>
#include <QPrintDialog>
#include <QPrinter>
#include <QRegularExpression>
#include <QSettings>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextList>
#include <QWindow>

namespace {

// Liberation Serif stands in where Times New Roman isn't installed; it has
// the same measurements, so pages break in the same places.
const QString paperFont = QStringLiteral("Times New Roman");
constexpr int paperPointSize = 12;
constexpr int doubleSpaced = 200;

const char *nameKey = "mla/name";
const char *teacherKey = "mla/teacher";
const char *courseKey = "mla/course";

const QRegularExpression &titleLine() {
    static const QRegularExpression line(QStringLiteral("^ {0,3}#\\s+(.+?)(?:\\s+#+)?\\s*$"));
    return line;
}

bool isWorksCited(const QString &text) {
    static const QRegularExpression heading(QStringLiteral("^\\s*works\\s+cited\\s*:?\\s*$"),
                                            QRegularExpression::CaseInsensitiveOption);
    return heading.match(text).hasMatch();
}

// A line of the heading as a Markdown paragraph of its own, read literally.
QString literalParagraph(const QString &text) {
    static const QString special = QStringLiteral("\\`*_{}[]()#+-.!<>|~");
    QString escaped;
    for (const QChar c : text.simplified()) {
        if (special.contains(c))
            escaped += QLatin1Char('\\');
        escaped += c;
    }
    return escaped + QStringLiteral("\n\n");
}

QFont paperQFont() {
    QFont font(paperFont);
    font.setPointSize(paperPointSize);
    return font;
}

} // namespace

MlaPaper::MlaPaper(QObject *parent) : QObject(parent) {}

QString MlaPaper::titleOf(const QString &markdown) {
    for (const QString &line : markdown.split(QLatin1Char('\n'))) {
        if (line.trimmed().isEmpty())
            continue;
        const auto match = titleLine().match(line);
        return match.hasMatch() ? match.captured(1).trimmed() : QString();
    }
    return {};
}

QString MlaPaper::withoutTitle(const QString &markdown) {
    if (titleOf(markdown).isEmpty())
        return markdown;
    QStringList lines = markdown.split(QLatin1Char('\n'));
    while (!lines.isEmpty() && lines.first().trimmed().isEmpty())
        lines.removeFirst();
    lines.removeFirst();
    while (!lines.isEmpty() && lines.first().trimmed().isEmpty())
        lines.removeFirst();
    return lines.join(QLatin1Char('\n'));
}

QString MlaPaper::lastName(const QString &name) {
    const QString simple = name.simplified();
    const int comma = simple.indexOf(QLatin1Char(','));
    if (comma >= 0)
        return simple.left(comma).trimmed();
    return simple.section(QLatin1Char(' '), -1);
}

QString MlaPaper::headingDate(const QDate &date) {
    return QLocale(QLocale::English, QLocale::UnitedStates).toString(date, QStringLiteral("d MMMM yyyy"));
}

QVariantMap MlaPaper::headingFor(const QString &markdown) const {
    const QSettings settings;
    return {{QStringLiteral("name"), settings.value(QLatin1String(nameKey)).toString()},
            {QStringLiteral("teacher"), settings.value(QLatin1String(teacherKey)).toString()},
            {QStringLiteral("course"), settings.value(QLatin1String(courseKey)).toString()},
            {QStringLiteral("date"), headingDate(QDate::currentDate())},
            {QStringLiteral("title"), titleOf(markdown)}};
}

std::unique_ptr<QTextDocument> MlaPaper::layout(const QString &markdown, const Heading &heading,
                                                QPaintDevice *device) {
    const qreal inchX = device->logicalDpiX();
    const qreal inchY = device->logicalDpiY();
    const qreal half = inchX / 2;

    // The heading and title go in as paragraphs of their own, so one pass
    // below sets every block.
    QString source;
    int headingBlocks = 0;
    for (const QString &line : {heading.name, heading.teacher, heading.course, heading.date}) {
        if (line.trimmed().isEmpty())
            continue;
        source += literalParagraph(line);
        ++headingBlocks;
    }
    const bool hasTitle = !heading.title.trimmed().isEmpty();
    if (hasTitle)
        source += literalParagraph(heading.title);
    source += withoutTitle(markdown);

    auto paper = std::make_unique<QTextDocument>();
    paper->documentLayout()->setPaintDevice(device);
    paper->setDocumentMargin(0);
    paper->setDefaultFont(paperQFont());
    paper->setPageSize(QSizeF(device->width() - 2 * inchX, device->height() - 2 * inchY));
    paper->setMarkdown(source, QTextDocument::MarkdownDialectGitHub);

    // One typeface and size throughout, in black, with no link underlines.
    QTextCursor all(paper.get());
    all.select(QTextCursor::Document);
    QTextCharFormat plain;
    plain.setFontFamilies({paperFont});
    plain.setFontPointSize(paperPointSize);
    plain.setProperty(QTextFormat::FontSizeAdjustment, 0);
    plain.setForeground(Qt::black);
    plain.setFontUnderline(false);
    all.mergeCharFormat(plain);

    bool inWorksCited = false;
    int index = 0;
    for (QTextBlock block = paper->begin(); block.isValid(); block = block.next(), ++index) {
        QTextBlockFormat format = block.blockFormat();
        format.setTopMargin(0);
        format.setBottomMargin(0);
        format.setLineHeight(doubleSpaced, QTextBlockFormat::ProportionalHeight);
        format.setTextIndent(0);
        format.setAlignment(Qt::AlignLeft);
        QTextCharFormat weight;

        const bool isHeading = format.headingLevel() > 0;
        if (index < headingBlocks) {
            format.setLeftMargin(0);
        } else if (hasTitle && index == headingBlocks) {
            // MLA's title: centred, in plain type.
            format.setAlignment(Qt::AlignHCenter);
            format.setLeftMargin(0);
        } else if (isHeading && isWorksCited(block.text())) {
            inWorksCited = true;
            format.setAlignment(Qt::AlignHCenter);
            format.setPageBreakPolicy(QTextFormat::PageBreak_AlwaysBefore);
            format.setLeftMargin(0);
            weight.setFontWeight(QFont::Normal);
        } else if (isHeading) {
            inWorksCited = false;
            format.setLeftMargin(0);
            weight.setFontWeight(QFont::Bold);
        } else if (inWorksCited) {
            format.setLeftMargin(half);
            format.setTextIndent(-half);
        } else if (format.property(QTextFormat::BlockQuoteLevel).toInt() > 0) {
            format.setLeftMargin(half);
        } else if (!block.textList()) {
            format.setLeftMargin(0);
            format.setTextIndent(half);
        }
        format.setHeadingLevel(0);

        QTextCursor cursor(block);
        cursor.setBlockFormat(format);
        if (weight.hasProperty(QTextFormat::FontWeight)) {
            cursor.select(QTextCursor::BlockUnderCursor);
            cursor.mergeCharFormat(weight);
        }
    }
    return paper;
}

int MlaPaper::paint(QTextDocument *paper, const Heading &heading, QPagedPaintDevice *device) {
    const qreal inchX = device->logicalDpiX();
    const qreal inchY = device->logicalDpiY();
    const QSizeF body = paper->pageSize();
    const int pages = paper->pageCount();
    const QString surname = lastName(heading.name);

    QPainter painter(device);
    QFont font = paperQFont();
    painter.setFont(font);
    for (int page = 0; page < pages; ++page) {
        if (page > 0)
            device->newPage();

        // The running head: last name and page number, half an inch down,
        // flush with the right margin.
        const QRectF head(inchX, inchY / 2, body.width(), inchY / 2);
        painter.setPen(Qt::black);
        painter.drawText(head, Qt::AlignRight | Qt::AlignTop,
                         (surname.isEmpty() ? QString() : surname + QLatin1Char(' '))
                             + QString::number(page + 1));

        painter.save();
        painter.translate(inchX, inchY - page * body.height());
        const QRectF clip(0, page * body.height(), body.width(), body.height());
        painter.setClipRect(clip);
        QAbstractTextDocumentLayout::PaintContext context;
        context.clip = clip;
        context.palette.setColor(QPalette::Text, Qt::black);
        paper->documentLayout()->draw(&painter, context);
        painter.restore();
    }
    return pages;
}

void MlaPaper::print(const QString &markdown, const QVariantMap &fields) {
    const Heading heading{fields.value(QStringLiteral("name")).toString().simplified(),
                          fields.value(QStringLiteral("teacher")).toString().simplified(),
                          fields.value(QStringLiteral("course")).toString().simplified(),
                          fields.value(QStringLiteral("date")).toString().simplified(),
                          fields.value(QStringLiteral("title")).toString().simplified()};
    QSettings settings;
    settings.setValue(QLatin1String(nameKey), heading.name);
    settings.setValue(QLatin1String(teacherKey), heading.teacher);
    settings.setValue(QLatin1String(courseKey), heading.course);

    QPrinter printer(QPrinter::HighResolution);
    printer.setPageSize(QPageSize(QPageSize::Letter));
    printer.setFullPage(true);
    printer.setDocName(heading.title.isEmpty() ? QStringLiteral("Paper") : heading.title);
    QPrintDialog dialog(&printer);
    dialog.setWindowTitle(tr("Print in MLA format"));
    dialog.winId();
    if (dialog.windowHandle() && QGuiApplication::focusWindow())
        dialog.windowHandle()->setTransientParent(QGuiApplication::focusWindow());
    if (dialog.exec() != QDialog::Accepted)
        return;
    printer.setFullPage(true);

    const auto paper = layout(markdown, heading, &printer);
    paint(paper.get(), heading, &printer);
}
