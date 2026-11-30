#pragma once

#include "document.h"
#include "folds.h"

#include <QDate>
#include <QString>
#include <QStringList>
#include <QTime>

#include <expected>
#include <functional>
#include <optional>

namespace topdo {

// ~/.config/topdo/topdo.conf: the config file shared by the widget, the CLI and the MCP server.
QString defaultConfigFile();

// The todo folder: the `dir` key of the config file, or ~/Documents/todo if there is none. A
// leading "~/" means the home folder.
QString configuredDir(const QString &configFile);

// The panel's look: the `theme` key of the config file, "plasma" or "paper"; anything else, or
// none, is "plasma". See docs/design/widget.md, "Themes".
QString configuredTheme(const QString &configFile);

// The sync server's address: the `sync` key of the config file, or empty for no sync. See
// docs/design/sync.md.
QString configuredSyncServer(const QString &configFile);

// The waking day covered by wrap-up, in minutes since midnight. Default 08:00 to 23:00.
struct DayWindow {
    int start = 8 * 60;
    int end = 23 * 60;

    friend bool operator==(const DayWindow &, const DayWindow &) = default;
};

// When the badge starts offering the evening wrap-up: the `wrapup` key, HH:MM; 22:00 if there is
// none or it isn't a time. See docs/design/wrapup.md, "The config file".
QTime configuredWrapUpTime(const QString &configFile);

// The waking day for wrap-up: the `day` key, HH:MM-HH:MM; 08:00-23:00 if missing or invalid.
DayWindow configuredDayWindow(const QString &configFile);

// Wrap-up's areas, in their order: the `areas` key, words split at spaces; the six defaults if
// there is none.
QStringList configuredAreas(const QString &configFile);

// The journal's questions: the `questions` key, split at "|"; three defaults if there is none.
QStringList configuredQuestions(const QString &configFile);

// The journal's heading for the one thing for tomorrow: the `tomorrow` key, or "The one thing for
// tomorrow".
QString configuredTomorrowPrompt(const QString &configFile);

// ~/.config/topdo/token: the sync server's secret token, kept out of the config file so that it
// can sit in a dotfiles repository.
QString defaultTokenFile();

// Sets the `sync` key of the config file, keeping its other keys. For devices without a text
// editor at hand, such as the phone.
std::expected<void, QString> setSyncServer(const QString &configFile, const QString &server);

// Writes the sync token into its file, readable only by the user.
std::expected<void, QString> saveToken(const QString &tokenFile, const QString &token);

// ~/.local/state/topdo/folds: what the todo column folds, on this computer only.
QString defaultFoldsFile();

// Reads the folds file; a missing file reads as no folds.
std::expected<Folds, QString> loadFolds(const QString &path);

// Writes the folds file atomically, creating its folder if needed.
std::expected<void, QString> saveFolds(const QString &path, const Folds &folds);

// ~/.local/state/topdo/review: the day of the last weekly review, on this computer only, one
// "YYYY-MM-DD" line. See docs/design/gtd.md, "Weekly review".
QString defaultReviewFile();

// The day in the review file, or another file of one date such as the wrap-up file; nothing for a
// missing file or one that holds no date.
std::optional<QDate> loadReviewDate(const QString &path);

// Writes the review file atomically, creating its folder if needed.
std::expected<void, QString> saveReviewDate(const QString &path, QDate day);

// ~/.local/state/topdo/wrapup: the last day wrapped up, on this computer only, one "YYYY-MM-DD"
// line, read and written with loadReviewDate() and saveReviewDate(). See docs/design/wrapup.md.
QString defaultWrapUpFile();

// ~/.local/state/topdo/phone: synced daily phone activity files, "YYYY-MM-DD.txt". See
// docs/design/phone.md, "Syncing phone activity to the desktop".
QString defaultPhoneDir();
QString phoneFilePath(const QString &phoneDir, QDate day);

// The todo file in a todo folder.
QString todoFilePath(const QString &dir);

// The deadlines file in a todo folder: ddl.txt, read and written with load(), save() and
// update() as the todo file is. See docs/design/deadlines.md.
QString deadlineFilePath(const QString &dir);

// The timer's file in a todo folder: time.txt, read and written with load(), save() and update()
// as the todo file is. See docs/design/timer.md.
QString timeFilePath(const QString &dir);

// The projects' outcomes in a todo folder: projects.txt, read and written with load(), save() and
// update() as the todo file is. See docs/design/project-page.md.
QString projectsFilePath(const QString &dir);

// The journal's folder in a todo folder, journal/, and the file of one day in that folder,
// 2026-11-28.md. See docs/design/wrapup.md, "The journal".
QString journalDirPath(const QString &dir);
QString journalFilePath(const QString &journalDir, QDate day);

// Writes a journal edited from `base`, the text as the panel read it. If the file changed on disk
// since, the two are merged line by line (merge3()), so neither side's lines are lost. Returns
// what the file now holds.
std::expected<Document, QString>
saveJournal(const QString &path, const Document &base, const Document &edited);

// Reads a todo file. A missing file reads as an empty document; the first save creates it.
std::expected<Document, QString> load(const QString &path);

// Writes a todo file, creating its folder if needed. Creating todo.txt also writes manualText()
// as README.md into its folder, unless one is there. The write is atomic: after a crash the file
// is either the old one or the new one, never half of each.
std::expected<void, QString> save(const QString &path, const Document &document);

// A change to the todo file that can fail, for example on a number that isn't a todo.
using Change = std::function<std::expected<Document, QString>(const Document &)>;

// Reads the file, applies `change`, and writes the result if it differs. Every edit starts from
// what is on disk at that moment, so an edit made elsewhere in between isn't lost. A change that
// fails writes nothing and returns its message.
std::expected<Document, QString> update(const QString &path, const Change &change);

} // namespace topdo
