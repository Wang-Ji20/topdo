#include "mcp.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>

namespace {

// A todo folder with a todo.txt, and a way to send the server a session of messages.
class Server {
  public:
    explicit Server(const QByteArray &todoFile) {
        QFile file(m_dir.filePath("todo.txt"));
        if (!file.open(QIODevice::WriteOnly)) {
            qFatal("cannot write the test todo file");
        }
        file.write(todoFile);
    }

    // Sends one message per object and returns the answers, one object per answer line.
    [[nodiscard]] QList<QJsonObject> send(const QList<QJsonObject> &messages) const {
        QString input;
        for (const QJsonObject &message : messages) {
            input += QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact));
            input += u'\n';
        }
        return sendText(input);
    }

    [[nodiscard]] QList<QJsonObject> sendText(QString input) const {
        QString output;
        QString log;
        QTextStream in(&input);
        QTextStream out(&output);
        QTextStream err(&log);
        topdo::runMcp({"--dir", m_dir.path()}, in, out, err);
        QList<QJsonObject> answers;
        for (const QString &line : output.split(u'\n', Qt::SkipEmptyParts)) {
            answers.append(QJsonDocument::fromJson(line.toUtf8()).object());
        }
        return answers;
    }

    // Calls one tool and returns its result.
    [[nodiscard]] QJsonObject call(const QString &name, const QJsonObject &arguments) const {
        const QJsonObject params{{"name", name}, {"arguments", arguments}};
        const QJsonObject message{
            {"jsonrpc", "2.0"},
            {"id", 1},
            {"method", "tools/call"},
            {"params", params},
        };
        return send({message}).first().value("result").toObject();
    }

    [[nodiscard]] QByteArray contents() const {
        QFile file(m_dir.filePath("todo.txt"));
        if (!file.open(QIODevice::ReadOnly)) {
            return {};
        }
        return file.readAll();
    }

  private:
    QTemporaryDir m_dir;
};

QString textOf(const QJsonObject &result) {
    return result.value("content").toArray().first().toObject().value("text").toString();
}

QByteArray exampleFile() {
    return "Paper +AidWalk id:1\n"
           "x 2026-11-20 Run baselines p:1\n"
           "Buy milk @shop\n";
}

QJsonObject request(int id, const QString &method, const QJsonObject &params = {}) {
    return {{"jsonrpc", "2.0"}, {"id", id}, {"method", method}, {"params", params}};
}

} // namespace

class TestMcp : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void initializes_data() {
        QTest::addColumn<QString>("asked");
        QTest::addColumn<QString>("answered");

        QTest::newRow("known") << "2025-03-26" << "2025-03-26";
        QTest::newRow("unknown: the newest") << "2099-01-01" << "2025-06-18";
    }

    void initializes() {
        QFETCH(QString, asked);
        QFETCH(QString, answered);
        const Server server(exampleFile());

        const QList<QJsonObject> answers = server.send({
            request(1, "initialize", {{"protocolVersion", asked}}),
            {{"jsonrpc", "2.0"}, {"method", "notifications/initialized"}},
            request(2, "ping"),
        });

        QCOMPARE(answers.size(), 2); // the notification gets no answer
        const QJsonObject result = answers.at(0).value("result").toObject();
        QCOMPARE(result.value("protocolVersion").toString(), answered);
        QVERIFY(result.value("capabilities").toObject().contains("tools"));
        QCOMPARE(answers.at(1).value("id").toInt(), 2);
        QCOMPARE(answers.at(1).value("result").toObject(), QJsonObject{});
    }

    void listsItsTools() {
        const Server server(exampleFile());

        const QJsonObject result = server.send({request(1, "tools/list")}).first();

        QStringList names;
        for (const auto &tool : result.value("result").toObject().value("tools").toArray()) {
            names.append(tool.toObject().value("name").toString());
            QVERIFY(tool.toObject().value("inputSchema").toObject().contains("properties"));
        }
        QCOMPARE(names,
                 (QStringList{"list_todos",
                              "add_todo",
                              "complete_todos",
                              "reopen_todos",
                              "edit_todo",
                              "remove_todos"}));
    }

    void listsTodos() {
        const Server server(exampleFile());

        QCOMPARE(textOf(server.call("list_todos", {})),
                 QString("1  Paper +AidWalk id:1\n3  Buy milk @shop"));
        QCOMPARE(textOf(server.call("list_todos", {{"all", true}})).count(u'\n'), 2);
        QCOMPARE(textOf(Server({}).call("list_todos", {})), QString("no todos"));
    }

    void addsTodos() {
        const Server server(exampleFile());

        QCOMPARE(textOf(server.call("add_todo", {{"text", "Pay\nrent"}, {"project", "Home"}})),
                 QString("added: Pay rent +Home"));
        QCOMPARE(textOf(server.call("add_todo", {{"text", "Write discussion"}, {"under", 1}})),
                 QString("added: Write discussion p:1"));
        QCOMPARE(server.contents(),
                 exampleFile().replace("Run baselines p:1\n",
                                       "Run baselines p:1\nWrite discussion p:1\n") +
                     "Pay rent +Home\n");
    }

    void ticksEditsAndRemoves() {
        const Server server(exampleFile());

        QCOMPARE(textOf(server.call("complete_todos", {{"numbers", QJsonArray{3}}})),
                 QString("completed: 3"));
        QCOMPARE(textOf(server.call("reopen_todos", {{"numbers", QJsonArray{2}}})),
                 QString("reopened: 2"));
        QCOMPARE(textOf(server.call("edit_todo", {{"number", 2}, {"text", "Run all p:1"}})),
                 QString("edited: Run all p:1"));
        QVERIFY(textOf(server.call("remove_todos", {{"numbers", QJsonArray{1}}}))
                    .startsWith("removed: 1;"));

        QVERIFY(server.contents().startsWith("x "));
        QVERIFY(server.contents().endsWith(" Buy milk @shop\n"));
        QCOMPARE(server.contents().count('\n'), 1); // Paper went, with its step
    }

    // A tool's own errors come back as results the assistant can read; the file stays.
    void reportsToolErrors_data() {
        QTest::addColumn<QString>("tool");
        QTest::addColumn<QJsonObject>("arguments");
        QTest::addColumn<QString>("message");

        QTest::newRow("no such todo")
            << "complete_todos" << QJsonObject{{"numbers", QJsonArray{2, 9}}} << "no todo 9";
        QTest::newRow("empty text")
            << "add_todo" << QJsonObject{{"text", "  "}} << "add_todo needs the todo's text";
        QTest::newRow("project and under")
            << "add_todo" << QJsonObject{{"text", "a"}, {"project", "X"}, {"under", 1}}
            << "add_todo takes project or under, not both";
        QTest::newRow("under no todo")
            << "add_todo" << QJsonObject{{"text", "a"}, {"under", 7}} << "no todo 7";
    }

    void reportsToolErrors() {
        QFETCH(QString, tool);
        QFETCH(QJsonObject, arguments);
        QFETCH(QString, message);
        const Server server(exampleFile());

        const QJsonObject result = server.call(tool, arguments);

        QVERIFY(result.value("isError").toBool());
        QCOMPARE(textOf(result), message);
        QCOMPARE(server.contents(), exampleFile());
    }

    void reportsProtocolErrors_data() {
        QTest::addColumn<QString>("line");
        QTest::addColumn<int>("code");

        QTest::newRow("not JSON") << "nonsense" << -32700;
        QTest::newRow("no method") << R"({"jsonrpc":"2.0","id":1})" << -32600;
        QTest::newRow("unknown method") << R"({"jsonrpc":"2.0","id":1,"method":"frob"})" << -32601;
        QTest::newRow("unknown tool")
            << R"({"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":"x"}})" << -32602;
        QTest::newRow("numbers not integers")
            << R"({"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":"remove_todos","arguments":{"numbers":["1"]}}})"
            << -32602;
        QTest::newRow("text missing")
            << R"({"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":"add_todo","arguments":{}}})"
            << -32602;
    }

    void reportsProtocolErrors() {
        QFETCH(QString, line);
        QFETCH(int, code);
        const Server server(exampleFile());

        const QList<QJsonObject> answers = server.sendText(line + u'\n');

        QCOMPARE(answers.size(), 1);
        QCOMPARE(answers.first().value("error").toObject().value("code").toInt(), code);
        QCOMPARE(server.contents(), exampleFile());
    }
};

QTEST_GUILESS_MAIN(TestMcp)
#include "tst_mcp.moc"
