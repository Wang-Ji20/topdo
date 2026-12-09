// The web bridge against its golden files (docs/design/web.md, "Keeping both sides in step"). Each
// case in tests/data/web/ is NAME.in.json, the request, and NAME.out.json, the answer; NAME.txt,
// if there is one, is the request's "file", kept apart so it reads as a todo file.
#include "bridge.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTest>

using namespace Qt::StringLiterals;

namespace {

QString dataDir() { return QStringLiteral(TOPDO_TEST_DATA "/web"); }

QByteArray readFile(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        qFatal("cannot read %s", qPrintable(path));
    }
    return file.readAll();
}

QJsonObject readJson(const QString &path) {
    const QByteArray bytes = readFile(path);
    return QJsonDocument::fromJson(bytes).object();
}

// The request of a case, with NAME.txt as its file.
QByteArray requestOf(const QString &name) {
    QJsonObject request = readJson(dataDir() + u'/' + name + u".in.json");
    const QString file = dataDir() + u'/' + name + u".txt";
    if (QFile::exists(file)) {
        request.insert(u"file", QString::fromUtf8(readFile(file)));
    }
    return QJsonDocument(request).toJson(QJsonDocument::Compact);
}

} // namespace

class TestWeb : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void answersTheGoldenFiles_data() {
        QTest::addColumn<QString>("name");
        const QStringList requests = QDir(dataDir()).entryList({u"*.in.json"_s}, QDir::Files);
        QVERIFY(!requests.isEmpty());
        for (const QString &request : requests) {
            const QString name = request.chopped(QStringLiteral(".in.json").size());
            QTest::newRow(qPrintable(name)) << name;
        }
    }

    void answersTheGoldenFiles() {
        QFETCH(QString, name);
        const QByteArray answered = topdo::answer(requestOf(name));
        const QJsonObject expected = readJson(dataDir() + u'/' + name + u".out.json");
        const QJsonObject actual = QJsonDocument::fromJson(answered).object();
        if (actual != expected) {
            qWarning().noquote() << "answer:" << answered;
        }
        QCOMPARE(actual, expected);
    }

    void answersBadRequestsWithAnError() {
        const QJsonObject notJson = QJsonDocument::fromJson(topdo::answer("{")).object();
        QVERIFY(notJson.contains(u"error"));
        const QJsonObject noCall = QJsonDocument::fromJson(topdo::answer("{}")).object();
        QCOMPARE(noCall.value(u"error").toString(), u"no call \"\""_s);
    }
};

QTEST_GUILESS_MAIN(TestWeb)
#include "tst_web.moc"
