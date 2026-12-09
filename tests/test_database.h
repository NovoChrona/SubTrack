#pragma once

#include "database.h"

#include <QSqlDatabase>
#include <QString>
#include <QTemporaryDir>
#include <QUuid>

// Содержит отдельный файл SQLite и именованное соединение для одного случая.
class TestDatabase final {
public:
    TestDatabase()
        : connectionName(QStringLiteral("subtrack-test-") + QUuid::createUuid().toString(QUuid::WithoutBraces))
        , database(QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName))
    {
    }

    // Удаляем соединение до автоматической очистки временного каталога.
    ~TestDatabase()
    {
        database.close();
        database = QSqlDatabase();
        QSqlDatabase::removeDatabase(connectionName);
    }

    bool open(QString &error)
    {
        if (!directory.isValid()) {
            error = directory.errorString();
            return false;
        }
        return subtrack::openDatabase(database, path(), error);
    }

    QString path() const
    {
        return directory.filePath(QStringLiteral("subtrack-test.sqlite"));
    }

    QSqlDatabase &connection()
    {
        return database;
    }

private:
    QTemporaryDir directory;
    const QString connectionName;
    QSqlDatabase database;
};
