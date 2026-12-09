#pragma once

#include <QtTypes>

class QSqlDatabase;
class QString;

namespace subtrack {

// Создаёт аккаунт и возвращает его ID. При ошибке возвращает 0 и заполняет error.
qint64 registerUser(const QSqlDatabase &database, const QString &login, const QString &password, QString &error);

// Проверяет логин и пароль. Возвращает ID аккаунта или 0 с сообщением в error.
qint64 authenticateUser(const QSqlDatabase &database, const QString &login, const QString &password, QString &error);

} // namespace subtrack
