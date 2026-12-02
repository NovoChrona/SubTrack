#pragma once

#include <QtTypes>

class QSqlDatabase;
class QString;

namespace subtrack {

// Return the account ID, or zero on failure.
qint64 registerUser(const QSqlDatabase &database, const QString &login, const QString &password, QString &error);
qint64 authenticateUser(const QSqlDatabase &database, const QString &login, const QString &password, QString &error);

} // namespace subtrack
