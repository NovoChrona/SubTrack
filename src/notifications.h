#pragma once

#include <QDate>
#include <QList>
#include <QString>

#include <optional>

class QSqlDatabase;

namespace subtrack {

// Напоминание с данными подписки, полученными при соединении таблиц.
struct PaymentReminder {
    // ID и данные для строки таблицы уведомлений.
    qint64 id = 0;
    QString subscriptionName;
    qint64 priceMinor = 0;
    QString currency;
    QDate paymentDate;
    // Состояние, которое сохраняется в базе после прочтения.
    bool read = false;
};

// Создаёт недостающие напоминания и загружает их для активных подписок аккаунта.
std::optional<QList<PaymentReminder>> loadReminders(
    const QSqlDatabase &database, qint64 userId, const QDate &today, QString &error);

// Отмечает уведомление прочитанным, если оно относится к подписке этого пользователя.
bool markReminderRead(const QSqlDatabase &database, qint64 userId, qint64 reminderId, QString &error);

} // namespace subtrack
