#pragma once

#include <QDate>
#include <QList>
#include <QString>

#include <optional>

class QSqlDatabase;

namespace subtrack {

struct PaymentReminder {
    qint64 id = 0;
    QString subscriptionName;
    qint64 priceMinor = 0;
    QString currency;
    QDate paymentDate;
    bool read = false;
};

// Создаёт недостающие напоминания и загружает их для активных подписок аккаунта.
std::optional<QList<PaymentReminder>> loadReminders(
    const QSqlDatabase &database, qint64 userId, const QDate &today, QString &error);
bool markReminderRead(const QSqlDatabase &database, qint64 userId, qint64 reminderId, QString &error);

} // пространство имён subtrack
