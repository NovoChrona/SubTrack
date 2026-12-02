#include "auth.h"

#include <QByteArray>
#include <QList>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QString>
#include <QVariant>
#include <qt_windows.h>
#include <bcrypt.h>

namespace {

constexpr int iterations = 600000;
constexpr int saltSize = 16;
constexpr int digestSize = 32;

QByteArray deriveKey(QByteArray password, QByteArray salt, int rounds)
{
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG) < 0)
        return {};

    QByteArray digest(digestSize, Qt::Uninitialized);
    const NTSTATUS status = BCryptDeriveKeyPBKDF2(
        algorithm,
        reinterpret_cast<PUCHAR>(password.data()), static_cast<ULONG>(password.size()),
        reinterpret_cast<PUCHAR>(salt.data()), static_cast<ULONG>(salt.size()),
        rounds, reinterpret_cast<PUCHAR>(digest.data()), digestSize, 0);
    BCryptCloseAlgorithmProvider(algorithm, 0);
    return status >= 0 ? digest : QByteArray();
}

QString passwordHash(const QString &password)
{
    QByteArray salt(saltSize, Qt::Uninitialized);
    if (BCryptGenRandom(nullptr, reinterpret_cast<PUCHAR>(salt.data()), saltSize, BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0)
        return {};

    const QByteArray digest = deriveKey(password.toUtf8(), salt, iterations);
    if (digest.isEmpty())
        return {};

    return QString::fromLatin1("pbkdf2-sha256$" + QByteArray::number(iterations)
        + '$' + salt.toHex() + '$' + digest.toHex());
}

bool matchesPassword(const QString &password, const QString &storedHash)
{
    const QList<QByteArray> parts = storedHash.toLatin1().split('$');
    if (parts.size() != 4 || parts[0] != "pbkdf2-sha256")
        return false;

    bool roundsOk = false;
    const int rounds = parts[1].toInt(&roundsOk);
    const QByteArray salt = QByteArray::fromHex(parts[2]);
    const QByteArray savedDigest = QByteArray::fromHex(parts[3]);
    if (!roundsOk || rounds <= 0 || rounds > 2000000 || salt.size() != saltSize || savedDigest.size() != digestSize)
        return false;

    const QByteArray digest = deriveKey(password.toUtf8(), salt, rounds);
    if (digest.size() != digestSize)
        return false;

    unsigned char difference = 0;
    for (int i = 0; i < digestSize; ++i)
        difference |= static_cast<unsigned char>(digest[i] ^ savedDigest[i]);
    return difference == 0;
}

} // namespace

qint64 subtrack::registerUser(const QSqlDatabase &database, const QString &login, const QString &password, QString &error)
{
    error.clear();
    if (login.trimmed().isEmpty() || password.isEmpty()) {
        error = QStringLiteral("Заполните логин и пароль.");
        return 0;
    }

    const QString hash = passwordHash(password);
    if (hash.isEmpty()) {
        error = QStringLiteral("Не удалось защитить пароль.");
        return 0;
    }

    QSqlQuery query(database);
    if (query.prepare(QStringLiteral(
            "INSERT INTO users (login, password_hash) VALUES (?, ?) ON CONFLICT(login) DO NOTHING"))) {
        query.addBindValue(login.trimmed());
        query.addBindValue(hash);
        if (query.exec()) {
            if (query.numRowsAffected() == 1)
                return query.lastInsertId().toLongLong();
            error = QStringLiteral("Такой логин уже занят.");
            return 0;
        }
    }
    error = QStringLiteral("Не удалось создать аккаунт. %1").arg(query.lastError().text());
    return 0;
}

qint64 subtrack::authenticateUser(const QSqlDatabase &database, const QString &login, const QString &password, QString &error)
{
    error.clear();
    QSqlQuery query(database);
    if (query.prepare(QStringLiteral("SELECT user_id, password_hash FROM users WHERE login = ?"))) {
        query.addBindValue(login.trimmed());
        if (query.exec()) {
            if (query.next() && matchesPassword(password, query.value(1).toString()))
                return query.value(0).toLongLong();
            if (!query.lastError().isValid()) {
                error = QStringLiteral("Неверный логин или пароль.");
                return 0;
            }
        }
    }
    error = QStringLiteral("Не удалось выполнить вход. %1").arg(query.lastError().text());
    return 0;
}
