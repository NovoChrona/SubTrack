#include "database.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QStringConverter>
#include <QStringList>
#include <QTextStream>
#include <QVariant>

namespace {

// Выбирает готовый запрос для разрешённой таблицы. Для аккаунтов выводит только ID и логин.
QString selectStatement(const QString &table)
{
    if (table == QStringLiteral("users"))
        return QStringLiteral("SELECT user_id, login FROM users ORDER BY user_id");
    if (table == QStringLiteral("subscriptions"))
        return QStringLiteral("SELECT * FROM subscriptions ORDER BY subscription_id");
    if (table == QStringLiteral("notifications"))
        return QStringLiteral("SELECT * FROM notifications ORDER BY notification_id");
    return {};
}

// Читает существующую базу и выводит заголовки, строки и их количество в консоль.
bool printTable(QSqlDatabase &database, const QString &path, const QString &statement, QString &error)
{
    // Режим просмотра открывает файл только для чтения.
    database.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY"));
    database.setDatabaseName(path);
    if (!database.open()) {
        error = database.lastError().text();
        return false;
    }

    // Выполняем заранее выбранный запрос и проверяем ошибку драйвера.
    QSqlQuery query(database);
    if (!query.exec(statement)) {
        error = query.lastError().text();
        return false;
    }

    // Заголовки колонок берём из результата запроса. Для вывода используем UTF-8.
    QTextStream output(stdout);
    output.setEncoding(QStringConverter::Utf8);
    const QSqlRecord columns = query.record();
    QStringList names;
    for (int i = 0; i < columns.count(); ++i)
        names.append(columns.fieldName(i));
    output << names.join(QLatin1Char('\t')) << '\n';

    // Значения в каждой строке разделяем табуляцией.
    int rowCount = 0;
    while (query.next()) {
        QStringList values;
        for (int i = 0; i < columns.count(); ++i)
            values.append(query.value(i).toString());
        output << values.join(QLatin1Char('\t')) << '\n';
        ++rowCount;
    }
    if (query.lastError().isValid()) {
        error = query.lastError().text();
        return false;
    }
    output << "Rows: " << rowCount << '\n';
    return true;
}

} // namespace

// Запускает консольную утилиту в режиме создания базы или просмотра таблицы.
int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("SubTrack"));

    // Параметр database выбирает файл, а table переключает утилиту в режим просмотра.
    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Initialize or inspect the SubTrack SQLite database."));
    parser.addHelpOption();
    const QCommandLineOption databaseOption(
        QStringList{QStringLiteral("d"), QStringLiteral("database")},
        QStringLiteral("SQLite database file."), QStringLiteral("path"));
    const QCommandLineOption tableOption(
        QStringLiteral("table"), QStringLiteral("Print users, subscriptions, or notifications in read-only mode."),
        QStringLiteral("name"));
    parser.addOption(databaseOption);
    parser.addOption(tableOption);
    parser.process(app);

    // Подключаем драйвер SQLite и разрешаем просмотр только известных таблиц.
    QTextStream errors(stderr);
    const QString path = subtrack::databasePath(parser.value(databaseOption));
    QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"));
    QString error;
    if (parser.isSet(tableOption)) {
        const QString statement = selectStatement(parser.value(tableOption));
        if (statement.isEmpty()) {
            errors << "Table must be users, subscriptions, or notifications.\n";
            return 1;
        }
        if (!path.isEmpty() && printTable(database, path, statement, error))
            return 0;
        errors << "Could not read table: " << (path.isEmpty() ? QStringLiteral("No database path.") : error) << '\n';
        return 1;
    }

    // В режиме инициализации открываем базу с проверкой схемы.
    if (!subtrack::openDatabase(database, path, error)) {
        errors << "Could not initialize database: " << error << '\n';
        return 1;
    }

    QTextStream(stdout) << "Database ready: " << path << '\n';
    return 0;
}
