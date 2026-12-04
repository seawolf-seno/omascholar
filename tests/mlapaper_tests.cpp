// Omascholar's MLA paper layout. Every name and source here is made up.

#include <QAbstractTextDocumentLayout>
#include <QPdfWriter>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextDocument>
#include <QtTest>

#include "mlapaper.h"

namespace {

const MlaPaper::Heading heading{"Maya Okafor", "Ms. Rivera", "English 10", "3 December 2026",
                                "Why Kelp Forests Matter"};

const QString essay = QStringLiteral(
    "# Why Kelp Forests Matter\n\n"
    "Kelp forests feed more than otters (Okafor 45).\n\n"
    "> A long quotation, set in from the margin.\n\n"
    "Urchins took over once the otters left.\n\n"
    "## Works Cited\n\n"
    "Okafor, Maya. *Tides of the Pacific*. Harbor Press, 2021.\n");

QTextBlock blockStarting(QTextDocument *paper, const QString &text) {
    for (QTextBlock block = paper->begin(); block.isValid(); block = block.next()) {
        if (block.text().startsWith(text))
            return block;
    }
    return {};
}

} // namespace

class MlaPaperTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        m_pdf.reset(new QPdfWriter(m_dir.filePath("paper.pdf")));
        m_pdf->setResolution(300);
        m_pdf->setPageSize(QPageSize(QPageSize::Letter));
        m_pdf->setPageMargins(QMarginsF(0, 0, 0, 0));
        m_paper = MlaPaper::layout(essay, heading, m_pdf.get());
    }

    void titleAndName() {
        QCOMPARE(MlaPaper::titleOf(essay), QStringLiteral("Why Kelp Forests Matter"));
        QCOMPARE(MlaPaper::titleOf(QStringLiteral("Kelp.\n# Later")), QString());
        QVERIFY(MlaPaper::withoutTitle(essay).startsWith(QStringLiteral("Kelp forests")));
        QCOMPARE(MlaPaper::lastName(QStringLiteral("Maya R. Okafor")), QStringLiteral("Okafor"));
        QCOMPARE(MlaPaper::lastName(QStringLiteral("Okafor, Maya")), QStringLiteral("Okafor"));
        QCOMPARE(MlaPaper::headingDate(QDate(2026, 12, 3)), QStringLiteral("3 December 2026"));
    }

    void bodyIsOneInchInOnLetter() {
        // 8.5 by 11 inches less an inch each side, at 300 dots an inch.
        QCOMPARE(m_paper->pageSize(), QSizeF(6.5 * 300, 9 * 300));
    }

    void headingThenCentredTitle() {
        QTextBlock block = m_paper->begin();
        for (const QString &line : {"Maya Okafor", "Ms. Rivera", "English 10", "3 December 2026"}) {
            QCOMPARE(block.text(), line);
            QCOMPARE(block.blockFormat().alignment() & Qt::AlignHorizontal_Mask, Qt::AlignLeft);
            QCOMPARE(block.blockFormat().textIndent(), 0.0);
            block = block.next();
        }
        QCOMPARE(block.text(), QStringLiteral("Why Kelp Forests Matter"));
        QCOMPARE(block.blockFormat().alignment() & Qt::AlignHorizontal_Mask, Qt::AlignHCenter);
        // The paper's own "# " title isn't printed twice.
        QCOMPARE(block.next().text(), QStringLiteral("Kelp forests feed more than otters (Okafor 45)."));
    }

    void paragraphsDoubleSpacedAndIndented() {
        const QTextBlockFormat format = blockStarting(m_paper.get(), "Urchins").blockFormat();
        QCOMPARE(format.lineHeight(), 200.0);
        QCOMPARE(format.lineHeightType(), int(QTextBlockFormat::ProportionalHeight));
        QCOMPARE(format.textIndent(), 150.0);
        QCOMPARE(format.topMargin(), 0.0);
        QCOMPARE(format.bottomMargin(), 0.0);
    }

    void blockQuotationSetIn() {
        const QTextBlockFormat format = blockStarting(m_paper.get(), "A long quotation").blockFormat();
        QCOMPARE(format.leftMargin(), 150.0);
        QCOMPARE(format.textIndent(), 0.0);
    }

    void worksCitedOnItsOwnPageWithHangingIndents() {
        const QTextBlock title = blockStarting(m_paper.get(), "Works Cited");
        QCOMPARE(title.blockFormat().alignment() & Qt::AlignHorizontal_Mask, Qt::AlignHCenter);
        QCOMPARE(title.charFormat().fontWeight(), int(QFont::Normal));
        const qreal top = m_paper->documentLayout()->blockBoundingRect(title).top();
        QCOMPARE(top, m_paper->pageSize().height());

        const QTextBlockFormat entry = blockStarting(m_paper.get(), "Okafor, Maya.").blockFormat();
        QCOMPARE(entry.leftMargin(), 150.0);
        QCOMPARE(entry.textIndent(), -150.0);
    }

    void oneTypefaceAndSize() {
        for (QTextBlock block = m_paper->begin(); block.isValid(); block = block.next()) {
            for (auto it = block.begin(); !it.atEnd(); ++it) {
                const QTextCharFormat format = it.fragment().charFormat();
                QCOMPARE(format.fontFamilies().toStringList(), QStringList{"Times New Roman"});
                QCOMPARE(format.fontPointSize(), 12.0);
            }
        }
        // The source's italics stay.
        const QTextBlock entry = blockStarting(m_paper.get(), "Okafor, Maya.");
        bool italic = false;
        for (auto it = entry.begin(); !it.atEnd(); ++it)
            italic = italic || it.fragment().charFormat().fontItalic();
        QVERIFY(italic);
    }

    void printsEveryPage() {
        QCOMPARE(MlaPaper::paint(m_paper.get(), heading, m_pdf.get()), 2);
        m_pdf.reset();
        QVERIFY(QFileInfo(m_dir.filePath("paper.pdf")).size() > 1000);
    }

private:
    QTemporaryDir m_dir;
    std::unique_ptr<QPdfWriter> m_pdf;
    std::unique_ptr<QTextDocument> m_paper;
};

QTEST_MAIN(MlaPaperTest)
#include "mlapaper_tests.moc"
