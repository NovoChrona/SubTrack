#include "database.h"

#include <QDir>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QString>
#include <QVariant>

namespace {

// Версия схемы, которую поддерживает эта сборка.
constexpr int schemaVersion = 1;

// Таблицы создаются в порядке зависимостей внешних ключей.
constexpr const char *initialSchema[] = {
    // Аккаунты с уникальными логинами и данными для проверки паролей.
    R"sql(
        CREATE TABLE users (
            user_id INTEGER PRIMARY KEY,
            login TEXT NOT NULL UNIQUE,
            password_hash TEXT NOT NULL
        )
    )sql",
    // Подписки принадлежат аккаунтам. Проверки в SQL защищают формат полей.
    R"sql(
        CREATE TABLE subscriptions (
            subscription_id INTEGER PRIMARY KEY,
            user_id INTEGER NOT NULL REFERENCES users(user_id) ON DELETE CASCADE,
            name TEXT NOT NULL,
            category TEXT NOT NULL,
            price_minor INTEGER NOT NULL CHECK (typeof(price_minor) = 'integer' AND price_minor >= 0),
            currency TEXT NOT NULL CHECK (currency GLOB '[A-Z][A-Z][A-Z]'),
            billing_period TEXT NOT NULL CHECK (billing_period IN ('MONTHLY', 'YEARLY')),
            next_payment_date TEXT NOT NULL CHECK (
                date(next_payment_date, '+0 days') IS next_payment_date
            ),
            is_active INTEGER NOT NULL DEFAULT 1 CHECK (is_active IN (0, 1))
        )
    )sql",
    // Напоминания связаны с подписками и удаляются вместе с ними.
    R"sql(
        CREATE TABLE notifications (
            notification_id INTEGER PRIMARY KEY,
            subscription_id INTEGER NOT NULL
                REFERENCES subscriptions(subscription_id) ON DELETE CASCADE,
            reminder_date TEXT NOT NULL CHECK (
                date(reminder_date, '+0 days') IS reminder_date
            ),
            is_read INTEGER NOT NULL DEFAULT 0 CHECK (is_read IN (0, 1))
        )
    )sql",
    // Индексы по внешним ключам ускоряют поиск связанных строк.
    "CREATE INDEX subscriptions_user_idx ON subscriptions(user_id)",
    "CREATE INDEX notifications_subscription_idx ON notifications(subscription_id)"
};

} // namespace

// Использует путь из параметров запуска или стандартный локальный каталог Qt.
QString subtrack::databasePath(const QString &requestedPath)
{
    if (!requestedPath.isEmpty())
        return QFileInfo(requestedPath).absoluteFilePath();

    const QString directory = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    return directory.isEmpty() ? QString() : QDir(directory).filePath(QStringLiteral("subtrack.sqlite"));
}

// Открывает базу по указанному пути и оставляет соединение открытым при успехе.
bool subtrack::openDatabase(QSqlDatabase &database, const QString &path, QString &error)
{
    // Подготавливаем родительский каталог, в котором SQLite откроет или создаст файл.
    if (path.isEmpty()) {
        error = QStringLiteral("No application data directory is available.");
        return false;
    }
    const QString directory = QFileInfo(path).absolutePath();
    if (!QDir().mkpath(directory)) {
        error = QStringLiteral("Could not create database directory: %1").arg(directory);
        return false;
    }

    // При ошибке инициализации закрываем уже открытое соединение.
    database.setDatabaseName(path);
    if (!database.open()) {
        error = database.lastError().text();
        return false;
    }
    if (!initializeDatabase(database, error)) {
        database.close();
        return false;
    }
    return true;
}

// Проверяет соединение, включает внешние ключи и при первом запуске создаёт схему.
bool subtrack::initializeDatabase(const QSqlDatabase &database, QString &error)
{
    error.clear();
    if (!database.isOpen() || database.driverName() != QStringLiteral("QSQLITE")) {
        error = QStringLiteral("An open QSQLITE connection is required.");
        return false;
    }

    // Проверка внешних ключей задаётся отдельно для каждого соединения SQLite.
    QSqlQuery query(database);
    if (!query.exec(QStringLiteral("PRAGMA foreign_keys = ON"))
        || !query.exec(QStringLiteral("PRAGMA foreign_keys"))) {
        error = query.lastError().text();
        return false;
    }
    if (!query.next() || query.value(0).toInt() != 1) {
        error = QStringLiteral("SQLite foreign keys could not be enabled.");
        return false;
    }
    query.finish();

    // Захватываем право записи до чтения версии, чтобы два запуска
    // не пытались одновременно создать начальную схему.
    if (!query.exec(QStringLiteral("BEGIN IMMEDIATE"))) {
        error = query.lastError().text();
        return false;
    }
    // Откат отменяет изменения схемы и сохраняет причину ошибки для вызывающего кода.
    const auto rollback = [&query, &error](const QString &reason) {
        error = reason;
        query.finish();
        if (!query.exec(QStringLiteral("ROLLBACK")))
            error += QStringLiteral(" Rollback failed: ") + query.lastError().text();
        return false;
    };

    // Версия 0 означает, что приложение ещё не записало версию схемы.
    if (!query.exec(QStringLiteral("PRAGMA user_version")) || !query.next())
        return rollback(QStringLiteral("Could not read the SQLite schema version."));
    const int version = query.value(0).toInt();
    query.finish();

    // Записываем номер версии только после успешного создания всех таблиц и индексов.
    if (version == 0) {
        for (const char *statement : initialSchema) {
            if (!query.exec(QString::fromLatin1(statement)))
                return rollback(query.lastError().text());
        }
        if (!query.exec(QStringLiteral("PRAGMA user_version = %1").arg(schemaVersion)))
            return rollback(query.lastError().text());
    } else if (version != schemaVersion) {
        return rollback(QStringLiteral("Unsupported SQLite schema version: %1.").arg(version));
    }

    // Подтверждаем изменения схемы одной транзакцией.
    if (!query.exec(QStringLiteral("COMMIT")))
        return rollback(query.lastError().text());
    return true;
}
