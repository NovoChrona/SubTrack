#pragma once

class QSqlDatabase;
class QString;

namespace subtrack {

QString databasePath(const QString &requestedPath);
bool openDatabase(QSqlDatabase &database, const QString &path, QString &error);

// Initializes an open SQLite connection and enables foreign keys on it.
bool initializeDatabase(const QSqlDatabase &database, QString &error);

} // namespace subtrack
