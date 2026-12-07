// Omascholar's MLA citations. Every name and source here is made up.

#include <QJsonArray>
#include <QJsonObject>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "citations.h"
#include "liveshare.h"
#include "mlapaper.h"

namespace {

// Items a Repeater makes have a visual parent but no QObject one, so
// findChildren can't see them.
QList<QQuickItem *> itemsNamed(QQuickWindow *window, const QString &name) {
    QList<QQuickItem *> found;
    QList<QQuickItem *> todo{window->contentItem()};
    while (!todo.isEmpty()) {
        QQuickItem *item = todo.takeFirst();
        if (item->objectName() == name)
            found << item;
        todo << item->childItems();
    }
    return found;
}

QVariantMap source(std::initializer_list<std::pair<QString, QVariant>> fields) {
    QVariantMap map;
    for (const auto &field : fields)
        map.insert(field.first, field.second);
    return map;
}

const QVariantMap book = source({{"type", "book"},
                                 {"authors", "Maya Okafor"},
                                 {"title", "Tides of the Pacific"},
                                 {"publisher", "Harbor Press"},
                                 {"date", "2021"}});

const QVariantMap article = source({{"type", "article"},
                                    {"authors", "Maya Okafor; Luis Reyes"},
                                    {"title", "Kelp Forests in Warming Water"},
                                    {"container", "Journal of Coastal Studies"},
                                    {"volume", "12"},
                                    {"issue", "3"},
                                    {"date", "2023"},
                                    {"pages", "45-67"},
                                    {"url", "10.1234/jcs.2023.045"}});

const QVariantMap website = source({{"type", "website"},
                                    {"title", "How Sea Otters Use Tools"},
                                    {"container", "Ocean Facts"},
                                    {"publisher", "Ocean Facts"},
                                    {"url", "https://www.oceanfacts.example/otters/"},
                                    {"accessed", "2026-12-03"}});

} // namespace

class CitationsTest : public QObject {
    Q_OBJECT

private slots:
    void bookEntry() {
        QCOMPARE(Citations::entry(book),
                 QStringLiteral("Okafor, Maya. *Tides of the Pacific*. Harbor Press, 2021."));
    }

    void articleEntryWithTwoAuthorsAndADoi() {
        QCOMPARE(Citations::entry(article),
                 QStringLiteral("Okafor, Maya, and Luis Reyes. \"Kelp Forests in Warming Water.\" "
                                "*Journal of Coastal Studies*, vol. 12, no. 3, 2023, pp. 45-67, "
                                "https://doi.org/10.1234/jcs.2023.045."));
    }

    void websiteEntryWithoutAnAuthor() {
        // The publisher is the site itself, so it is left out, and so is the
        // web address's scheme.
        QCOMPARE(Citations::entry(website),
                 QStringLiteral("\"How Sea Otters Use Tools.\" *Ocean Facts*, "
                                "www.oceanfacts.example/otters. Accessed 3 Dec. 2026."));
    }

    void threeOrMoreAuthorsAreEtAl() {
        QVariantMap three = book;
        three["authors"] = "Okafor, Maya; Luis Reyes; Ana Lindqvist";
        QCOMPARE(Citations::entry(three),
                 QStringLiteral("Okafor, Maya, et al. *Tides of the Pacific*. Harbor Press, 2021."));
        QCOMPARE(Citations::inText(three, "12"), QStringLiteral("(Okafor et al. 12)"));
    }

    void anOrganizationIsKeptWhole() {
        QVariantMap byGroup = website;
        byGroup["authors"] = "Coast and Kelp Council";
        byGroup["organization"] = true;
        QVERIFY(Citations::entry(byGroup).startsWith(QStringLiteral("Coast and Kelp Council. ")));
        QCOMPARE(Citations::inText(byGroup, ""), QStringLiteral("(Coast and Kelp Council)"));
    }

    void aTitleKeepsItsOwnQuestionMark() {
        QVariantMap question = book;
        question["title"] = "Who Owns the Ocean?";
        QCOMPARE(Citations::entry(question),
                 QStringLiteral("Okafor, Maya. *Who Owns the Ocean?* Harbor Press, 2021."));
        QVariantMap page = website;
        page["title"] = "Can Kelp Come Back?";
        QVERIFY(Citations::entry(page).startsWith(QStringLiteral("\"Can Kelp Come Back?\" *Ocean")));
    }

    void inTextCitations() {
        QCOMPARE(Citations::inText(book, "45"), QStringLiteral("(Okafor 45)"));
        QCOMPARE(Citations::inText(book, ""), QStringLiteral("(Okafor)"));
        QCOMPARE(Citations::inText(article, "50-51"), QStringLiteral("(Okafor and Reyes 50-51)"));
        QCOMPARE(Citations::inText(website, ""), QStringLiteral("(\"How Sea Otters Use Tools\")"));
        QVariantMap untitledAuthor = book;
        untitledAuthor.remove("authors");
        untitledAuthor["title"] = "Tides: A History";
        QCOMPARE(Citations::inText(untitledAuthor, "3"), QStringLiteral("(*Tides* 3)"));
    }

    void datesInMlaForm() {
        QCOMPARE(Citations::mlaDate(QStringLiteral("2024-03-12")), QStringLiteral("12 Mar. 2024"));
        QCOMPARE(Citations::mlaDate(QStringLiteral("2024-05-01")), QStringLiteral("1 May 2024"));
        QCOMPARE(Citations::mlaDate(QStringLiteral("2024-09")), QStringLiteral("Sept. 2024"));
        QCOMPARE(Citations::mlaDate(QStringLiteral("Spring 2020")), QStringLiteral("Spring 2020"));
    }

    void firstCitationAddsTheWorksCitedSection() {
        const QString entry = Citations::entry(book);
        QVariantMap at = Citations::insertion(QStringLiteral("My essay."), entry);
        QCOMPARE(at["position"].toInt(), 9);
        QCOMPARE(at["text"].toString(), "\n\n## Works Cited\n\n" + entry + "\n");
        at = Citations::insertion(QStringLiteral("My essay.\n"), entry);
        QCOMPARE(at["text"].toString(), "\n## Works Cited\n\n" + entry + "\n");
        at = Citations::insertion(QString(), entry);
        QCOMPARE(at["text"].toString(), "## Works Cited\n\n" + entry + "\n");
    }

    void entriesStayInAlphabeticalOrder() {
        const QString document = QStringLiteral(
            "Essay.\n\n## Works Cited\n\nAdeyemi, Tunde. *Salt*. Harbor Press, 2019.\n\n"
            "Zhou, Lin. *Reefs*. Harbor Press, 2020.\n");
        const QString entry = Citations::entry(book);
        const QVariantMap at = Citations::insertion(document, entry);
        QCOMPARE(at["position"].toInt(), document.indexOf("Zhou"));
        QCOMPARE(at["text"].toString(), entry + "\n\n");

        QString updated = document;
        updated.insert(at["position"].toInt(), at["text"].toString());
        QVERIFY(Citations::insertion(updated, entry).isEmpty());
    }

    void aLeadingTheDoesNotCount() {
        const QString document = QStringLiteral("## Works Cited\n\nAdeyemi, Tunde. *Salt*. 2019.");
        const QString entry = QStringLiteral("*The Zebra Coast*. Harbor Press, 2018.");
        const QVariantMap at = Citations::insertion(document, entry);
        QCOMPARE(at["position"].toInt(), document.size());
        QCOMPARE(at["text"].toString(), "\n\n" + entry);
    }

    void anEmptySectionBeforeAnotherHeading() {
        const QString document = QStringLiteral("Essay.\n\nWorks Cited\n## Appendix\n");
        const QString entry = Citations::entry(book);
        const QVariantMap at = Citations::insertion(document, entry);
        QString updated = document;
        updated.insert(at["position"].toInt(), at["text"].toString());
        QCOMPARE(updated, "Essay.\n\nWorks Cited\n\n" + entry + "\n\n## Appendix\n");
    }

    void theLibraryKeepsNewestFirstWithoutRepeats() {
        QTemporaryDir dir;
        Citations citations(nullptr, dir.filePath("nested/sources.json"));
        QSignalSpy changed(&citations, &Citations::savedSourcesChanged);
        QVERIFY(citations.savedSources().isEmpty());

        QVariantMap withExtra = book;
        withExtra["somethingElse"] = "dropped";
        citations.saveSource(withExtra);
        citations.saveSource(website);
        citations.saveSource(book);
        QCOMPARE(changed.count(), 3);

        const QVariantList saved = citations.savedSources();
        QCOMPARE(saved.size(), 2);
        QCOMPARE(saved.at(0).toMap(), book);
        QCOMPARE(saved.at(1).toMap(), website);

        citations.forgetSource(book);
        QCOMPARE(citations.savedSources().size(), 1);
    }

    // The whole path in the real window: the dialog's Insert puts the
    // citation at the caret, starts Works Cited, and keeps the source.
    void insertingACitationInTheWindow() {
        static QStringList warnings;
        warnings.clear();
        const QtMessageHandler previous = qInstallMessageHandler(
            [](QtMsgType type, const QMessageLogContext &, const QString &message) {
                // Upstream's own QML warnings are upstream's; these are ours.
                if (type != QtDebugMsg && type != QtInfoMsg
                    && (message.contains(QStringLiteral("CiteDialog"))
                        || message.contains(QStringLiteral("ReferenceError"))
                        || message.contains(QStringLiteral("MlaPrintDialog"))
                        || message.contains(QStringLiteral("ShareDialog"))
                        || message.contains(QStringLiteral("NotesMargin"))
                        || message.contains(QStringLiteral("liveShare"))
                        || message.contains(QStringLiteral("citation"), Qt::CaseInsensitive)))
                    warnings << message;
            });

        QTemporaryDir dir;
        Backend backend;
        Citations citations(nullptr, dir.filePath("sources.json"));
        MlaPaper mla;
        LiveShare liveShare;
        QQmlEngine engine;
        engine.rootContext()->setContextProperty(QStringLiteral("liveShare"), &liveShare);
        engine.rootContext()->setContextProperty(QStringLiteral("mla"), &mla);
        engine.rootContext()->setContextProperty(QStringLiteral("backend"), &backend);
        engine.rootContext()->setContextProperty(QStringLiteral("citations"), &citations);
        QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("../src/Main.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        QScopedPointer<QObject> object(component.create());
        auto *window = qobject_cast<QQuickWindow *>(object.data());
        QVERIFY(window);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));

        // Nothing says the paper is shared until it is.
        QObject *notice = window->findChild<QObject *>(QStringLiteral("shareNotice"));
        QVERIFY(notice);
        QVERIFY(!notice->property("visible").toBool());

        QObject *editor = window->findChild<QObject *>(QStringLiteral("sourceEditor"));
        QObject *dialog = window->findChild<QObject *>(QStringLiteral("citeDialog"));
        QVERIFY(editor && dialog);
        editor->setProperty("text", QStringLiteral("Kelp is food."));
        QMetaObject::invokeMethod(editor, "forceActiveFocus");
        editor->setProperty("cursorPosition", 12);

        QTest::keyClick(window, Qt::Key_K, Qt::ControlModifier | Qt::ShiftModifier);
        QTRY_VERIFY(dialog->property("opened").toBool());
        dialog->setProperty("source", book);
        dialog->setProperty("page", QStringLiteral("45"));
        QCOMPARE(dialog->property("inText").toString(), QStringLiteral("(Okafor 45)"));
        QMetaObject::invokeMethod(dialog, "cite");

        QCOMPARE(backend.documentText(),
                 "Kelp is food (Okafor 45).\n\n## Works Cited\n\n" + Citations::entry(book) + "\n");
        QCOMPARE(editor->property("cursorPosition").toInt(), 24);
        QCOMPARE(citations.savedSources().size(), 1);

        // Print in MLA format starts from the paper's own title and today.
        QTRY_VERIFY(!dialog->property("visible").toBool());
        editor->setProperty("text", QStringLiteral("# Kelp Matters\n\nKelp is food."));
        QTest::keyClick(window, Qt::Key_P, Qt::ControlModifier | Qt::ShiftModifier);
        QObject *print = window->findChild<QObject *>(QStringLiteral("mlaPrintDialog"));
        QVERIFY(print);
        QTRY_VERIFY(print->property("opened").toBool());
        const QVariantMap heading = print->property("heading").toMap();
        QCOMPARE(heading.value("title").toString(), QStringLiteral("Kelp Matters"));
        QCOMPARE(heading.value("date").toString(), MlaPaper::headingDate(QDate::currentDate()));

        // The teacher's notes: highlighted words, and a card in the margin
        // level with them, clear of the paper.
        QMetaObject::invokeMethod(print, "close");
        QTRY_VERIFY(!print->property("visible").toBool());
        const QString paper = QStringLiteral("# Kelp Matters\n\nKelp forests feed sea otters and urchins.");
        editor->setProperty("text", paper);
        const int at = paper.indexOf(QStringLiteral("sea otters"));
        liveShare.receiveNotes(QJsonObject{
            {"text", LiveShare::textId(backend.documentText())},
            {"notes", QJsonArray{QJsonObject{{"id", "n1"}, {"start", at}, {"end", at + 10}, {"quote", "sea otters"},
                                             {"note", "Which otters? Name the species."}, {"t", 1700000000}}}}});
        QTRY_COMPARE(itemsNamed(window, "teacherNote").size(), 1);
        auto *card = itemsNamed(window, "teacherNote").first();
        auto *text = card->findChild<QObject *>(QStringLiteral("teacherNoteText"));
        QCOMPARE(text->property("text").toString(), QStringLiteral("Which otters? Name the species."));
        auto *editorItem = qobject_cast<QQuickItem *>(editor);
        QTRY_VERIFY(card->x() >= editorItem->x() + editorItem->width());
        QVERIFY(card->x() + card->width() <= window->width());
        const QList<QQuickItem *> boxes = itemsNamed(window, "noteHighlight");
        QVERIFY(!boxes.isEmpty());
        QRectF words;
        QMetaObject::invokeMethod(editor, "positionToRectangle", Q_RETURN_ARG(QRectF, words), Q_ARG(int, at));
        QCOMPARE(boxes.first()->y(), editorItem->y() + words.y());
        QCOMPARE(card->y(), editorItem->y() + words.y());

        // Clicking the note selects its words.
        QTest::mouseClick(window, Qt::LeftButton, {}, card->mapToScene(QPointF(card->width() / 2, card->height() / 2)).toPoint());
        QTRY_COMPARE(editor->property("selectedText").toString(), QStringLiteral("sea otters"));

        liveShare.stop();
        QTRY_VERIFY(itemsNamed(window, "teacherNote").isEmpty());

        qInstallMessageHandler(previous);
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join(QLatin1Char('\n'))));
    }
};

QTEST_MAIN(CitationsTest)
#include "citations_tests.moc"
