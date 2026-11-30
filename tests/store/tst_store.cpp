#include "edits.h"
#include "store.h"
#include "todos.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using topdo::Document;

namespace {

void writeFile(const QString &path, const QByteArray &bytes) {
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        qFatal("cannot write %s", qPrintable(path));
    }
    file.write(bytes);
}

QByteArray readFile(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        qFatal("cannot read %s", qPrintable(path));
    }
    return file.readAll();
}

Document tickFirst(const Document &document) {
    return topdo::setDone(document, 0, true, {2026, 11, 21});
}

} // namespace

class TestStore : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void loadsAMissingFileAsEmpty() {
        const QTemporaryDir dir;
        const auto loaded = topdo::load(dir.filePath("todo.txt"));

        QVERIFY(loaded);
        QCOMPARE(*loaded, Document{});
    }

    // Creating the todo file writes the manual beside it, but never over a README.md that is there.
    void writesTheManualWithANewFile() {
        const QTemporaryDir dir;
        const QString path = dir.filePath("todo.txt");
        const QString manual = dir.filePath("README.md");

        QVERIFY(topdo::save(path, {.lines = {"a"}}));
        QCOMPARE(readFile(manual), topdo::manualText().toUtf8());

        writeFile(manual, "mine\n");
        QFile::remove(path);
        QVERIFY(topdo::save(path, {.lines = {"a"}}));
        QCOMPARE(readFile(manual), QByteArray("mine\n"));
    }

    void onlyTheTodoFileBringsTheManual() {
        const QTemporaryDir dir;

        QVERIFY(topdo::save(
            topdo::journalFilePath(topdo::journalDirPath(dir.path()), QDate(2026, 11, 28)),
            {.lines = {"# day"}}));
        QVERIFY(topdo::save(dir.filePath("time.txt"), {.lines = {"x"}}));

        QVERIFY(!QFile::exists(dir.filePath("journal/README.md")));
        QVERIFY(!QFile::exists(dir.filePath("README.md")));
        QCOMPARE(readFile(dir.filePath("journal/2026-11-28.md")), QByteArray("# day\n"));
    }

    // An edit made in an editor while the panel showed the journal stays.
    void aJournalSaveKeepsWhatChangedOnDisk() {
        const QTemporaryDir dir;
        const QString path =
            topdo::journalFilePath(topdo::journalDirPath(dir.path()), QDate(2026, 11, 28));
        const Document base{.lines = {"# 2026-11-28 Saturday", "", "## Best", ""}};
        QVERIFY(topdo::save(path, base));
        writeFile(path, "# 2026-11-28 Saturday\n\n## Best\n\nfrom the editor\n");

        const Document panel{
            .lines = {"# 2026-11-28 Saturday", "", "## Best", "", "from the panel"}};
        const auto saved = topdo::saveJournal(path, base, panel);

        QVERIFY(saved);
        QCOMPARE(readFile(path),
                 QByteArray("# 2026-11-28 Saturday\n\n## Best\n\nfrom the panel\nfrom the "
                            "editor\n"));
        QCOMPARE(render(*saved), readFile(path));
    }

    void savesAndLoadsFolds() {
        const QTemporaryDir dir;
        const QString path = dir.filePath("state/topdo/folds");
        QCOMPARE(topdo::loadFolds(path), topdo::Folds{});
        const topdo::Folds folds{.groups = {"Work"}, .todos = {"1"}};

        QVERIFY(topdo::saveFolds(path, folds).has_value());

        QCOMPARE(topdo::loadFolds(path), folds);
    }

    void savesAndLoadsTheReviewDate() {
        const QTemporaryDir dir;
        const QString path = dir.filePath("state/topdo/review");
        QVERIFY(!topdo::loadReviewDate(path).has_value());

        QVERIFY(topdo::saveReviewDate(path, QDate(2026, 11, 26)).has_value());

        QCOMPARE(readFile(path), QByteArray("2026-11-26\n"));
        QCOMPARE(topdo::loadReviewDate(path), std::optional(QDate(2026, 11, 26)));
    }

    void namesTheDeadlineFile() { QCOMPARE(topdo::deadlineFilePath("/x"), QString("/x/ddl.txt")); }

    void namesTheTodoFile() { QCOMPARE(topdo::todoFilePath("/x"), QString("/x/todo.txt")); }

    void savesAndLoads() {
        const QTemporaryDir dir;
        const QString path = dir.filePath("todo.txt");
        const Document document{.lines = {"(A) a", "b +Work"}};

        QVERIFY(topdo::save(path, document));

        QCOMPARE(readFile(path), QByteArray("(A) a\nb +Work\n"));
        QCOMPARE(topdo::load(path).value(), document);
    }

    void saveCreatesTheFolder() {
        const QTemporaryDir dir;
        const QString path = dir.filePath("todo/nested/todo.txt");

        QVERIFY(topdo::save(path, {.lines = {"a"}}));
        QVERIFY(QFile::exists(path));
    }

    void reportsWhatFailed() {
        const QTemporaryDir dir;
        const QString notAFile = dir.path(); // a folder can't be read as a todo file
        const QString file = dir.filePath("file");
        writeFile(file, "x");
        const QString underAFile = file + "/todo.txt"; // its folder would be a file

        const auto loaded = topdo::load(notAFile);
        const auto saved = topdo::save(underAFile, {.lines = {"a"}});

        QVERIFY(!loaded);
        QVERIFY(loaded.error().contains(notAFile));
        QVERIFY(!saved);
        QVERIFY(saved.error().contains(file));
    }

    void updateWritesTheChange() {
        const QTemporaryDir dir;
        const QString path = dir.filePath("todo.txt");
        writeFile(path, "a\n");

        const auto updated = topdo::update(path, tickFirst);

        QVERIFY(updated);
        QCOMPARE(readFile(path), QByteArray("x 2026-11-21 a\n"));
    }

    void updateWritesNothingWhenTheChangeFails() {
        const QTemporaryDir dir;
        const QString path = dir.filePath("todo.txt");
        writeFile(path, "a\n");

        const auto updated =
            topdo::update(path, [](const Document &) -> std::expected<Document, QString> {
                return std::unexpected(QString("no todo 9"));
            });

        QCOMPARE(updated.error(), QString("no todo 9"));
        QCOMPARE(readFile(path), QByteArray("a\n"));
    }

    void updateLeavesAnUnchangedFileAlone() {
        const QTemporaryDir dir;
        const QString path = dir.filePath("todo.txt");

        const auto updated = topdo::update(path, [](const Document &document) { return document; });

        QVERIFY(updated);
        QVERIFY(!QFile::exists(path)); // nothing to write, so no empty file appears
    }

    // An edit made elsewhere since the last load (say, in a text editor) is kept.
    void updateStartsFromTheFileOnDisk() {
        const QTemporaryDir dir;
        const QString path = dir.filePath("todo.txt");
        writeFile(path, "a\n");
        const Document seen = topdo::load(path).value();
        writeFile(path, "a\nadded in an editor\n");

        const auto updated = topdo::update(path, tickFirst);

        QVERIFY(updated);
        QCOMPARE(seen.lines.size(), 1);
        QCOMPARE(readFile(path), QByteArray("x 2026-11-21 a\nadded in an editor\n"));
    }

    void readsTheTodoFolderFromTheConfig_data() {
        QTest::addColumn<QByteArray>("config");
        QTest::addColumn<QString>("dir");

        QTest::newRow("no config file") << QByteArray() << QDir::homePath() + "/Documents/todo";
        QTest::newRow("home") << QByteArray("dir=~/notes/todo\n")
                              << QDir::homePath() + "/notes/todo";
        QTest::newRow("absolute") << QByteArray("dir=/srv/todo\n") << QString("/srv/todo");
    }

    void readsTheTodoFolderFromTheConfig() {
        QFETCH(QByteArray, config);
        QFETCH(QString, dir);
        const QTemporaryDir temporary;
        const QString configFile = temporary.filePath("topdo.conf");
        if (!config.isEmpty()) {
            writeFile(configFile, config);
        }

        QCOMPARE(topdo::configuredDir(configFile), dir);
    }

    void readsTheSyncServerFromTheConfig() {
        const QTemporaryDir temporary;
        const QString configFile = temporary.filePath("topdo.conf");
        QCOMPARE(topdo::configuredSyncServer(configFile), QString());
        writeFile(configFile, "sync=https://topdo.example.workers.dev\n");
        QCOMPARE(topdo::configuredSyncServer(configFile), "https://topdo.example.workers.dev");
    }

    void writesTheSyncSettings() {
        const QTemporaryDir temporary;
        const QString configFile = temporary.filePath("topdo/topdo.conf");
        const QString tokenFile = temporary.filePath("topdo/token");
        QDir().mkpath(temporary.filePath("topdo"));
        writeFile(configFile, "theme=paper\n");
        QVERIFY(topdo::setSyncServer(configFile, "https://topdo.example.workers.dev").has_value());
        QVERIFY(topdo::saveToken(tokenFile, " abc123 ").has_value());
        QCOMPARE(topdo::configuredSyncServer(configFile), "https://topdo.example.workers.dev");
        QCOMPARE(topdo::configuredTheme(configFile), "paper");
        QFile token(tokenFile);
        QVERIFY(token.open(QIODevice::ReadOnly));
        QCOMPARE(token.readAll(), QByteArray("abc123\n"));
        QCOMPARE(token.permissions() & (QFileDevice::ReadGroup | QFileDevice::ReadOther),
                 QFileDevice::Permissions());
    }

    void readsTheThemeFromTheConfig_data() {
        QTest::addColumn<QByteArray>("config");
        QTest::addColumn<QString>("theme");

        QTest::newRow("no config file") << QByteArray() << QString("plasma");
        QTest::newRow("paper") << QByteArray("dir=~/todo\ntheme=paper\n") << QString("paper");
        QTest::newRow("unknown") << QByteArray("theme=neon\n") << QString("plasma");
    }

    void readsTheThemeFromTheConfig() {
        QFETCH(QByteArray, config);
        QFETCH(QString, theme);
        const QTemporaryDir temporary;
        const QString configFile = temporary.filePath("topdo.conf");
        if (!config.isEmpty()) {
            writeFile(configFile, config);
        }

        QCOMPARE(topdo::configuredTheme(configFile), theme);
    }

    void readsTheWrapUpKeysFromTheConfig() {
        const QTemporaryDir temporary;
        const QString configFile = temporary.filePath("topdo.conf");

        QCOMPARE(topdo::configuredWrapUpTime(configFile), QTime(22, 0));
        QCOMPARE(topdo::configuredAreas(configFile).size(), 6);
        QCOMPARE(topdo::configuredQuestions(configFile).size(), 3);
        QCOMPARE(topdo::configuredTomorrowPrompt(configFile),
                 QString("The one thing for tomorrow"));

        writeFile(configFile,
                  "wrapup=21:30\n"
                  "areas=杂务  学习 人\n"
                  "questions=What went well, and why?|今天什么让你意外？| \n"
                  "tomorrow=明天最想做成的一件事\n");

        QCOMPARE(topdo::configuredWrapUpTime(configFile), QTime(21, 30));
        QCOMPARE(topdo::configuredAreas(configFile), (QStringList{"杂务", "学习", "人"}));
        QCOMPARE(topdo::configuredQuestions(configFile),
                 (QStringList{"What went well, and why?", "今天什么让你意外？"}));
        QCOMPARE(topdo::configuredTomorrowPrompt(configFile), QString("明天最想做成的一件事"));
    }

    void aWrapUpTimeThatIsntOneIsTen() {
        const QTemporaryDir temporary;
        const QString configFile = temporary.filePath("topdo.conf");
        writeFile(configFile, "wrapup=late\n");

        QCOMPARE(topdo::configuredWrapUpTime(configFile), QTime(22, 0));
    }

    void readsTheDayWindowFromTheConfig() {
        const QTemporaryDir temporary;
        const QString missing = temporary.filePath("missing.conf");
        const QString custom = temporary.filePath("custom.conf");
        const QString invalid = temporary.filePath("invalid.conf");

        QCOMPARE(topdo::configuredDayWindow(missing), (topdo::DayWindow{8 * 60, 23 * 60}));

        writeFile(custom, "day=07:30-22:30\n");
        QCOMPARE(topdo::configuredDayWindow(custom), (topdo::DayWindow{450, 1350}));

        writeFile(invalid, "day=23:00-08:00\n"); // invalid: start >= end
        QCOMPARE(topdo::configuredDayWindow(invalid), (topdo::DayWindow{8 * 60, 23 * 60}));
    }
};

QTEST_GUILESS_MAIN(TestStore)
#include "tst_store.moc"
