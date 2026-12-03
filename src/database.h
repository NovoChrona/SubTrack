#pragma once

class QSqlDatabase;
class QString;

namespace subtrack {

// Выбирает абсолютный путь к заданной базе или файлу в каталоге данных приложения.
QString databasePath(const QString &requestedPath);

// Создаёт каталог при необходимости, открывает файл SQLite и проверяет схему.
bool openDatabase(QSqlDatabase &database, const QString &path, QString &error);

// Включает внешние ключи и подготавливает схему на уже открытом соединении SQLite.
bool initializeDatabase(const QSqlDatabase &database, QString &error);

} // namespace subtrack
