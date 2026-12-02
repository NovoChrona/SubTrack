#include "notifications.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace {

bool checkConnection(const QSqlDatabase &database, QString &error)
{
    error.clear();
    if (database.isOpen() && database.driverName() == QStringLiteral("QSQLITE"))
        return true;

    error = QStringLiteral("Для работы с уведомлениями требуется открытое соединение SQLite.");
    return false;
}

} // анонимное пространство имён

std::optional<QList<subtrack::PaymentReminder>> subtrack::loadReminders(
    const QSqlDatabase &database, qint64 userId, const QDate &today, QString &error)
{
    if (!checkConnection(database, error))
        return std::nullopt;

    const QString todayIso = today.toString(Qt::ISODate);
    if (todayIso.isEmpty()) {
        error = QStringLiteral("Не удалось определить дату для проверки напоминаний.");
        return std::nullopt;
    }

    QSqlQuery query(database);
    // Проверка наличия и вставка выполняются атомарно одним запросом.
    if (!query.prepare(QStringLiteral(
            "INSERT INTO notifications (subscription_id, reminder_date) "
            "SELECT s.subscription_id, date(s.next_payment_date, '-3 days') FROM subscriptions s "
            "WHERE s.user_id = ? AND s.is_active = 1 AND s.next_payment_date BETWEEN ? AND date(?, '+3 days') "
            "AND NOT EXISTS (SELECT 1 FROM notifications n WHERE n.subscription_id = s.subscription_id "
            "AND n.reminder_date = date(s.next_payment_date, '-3 days'))"))) {
        error = query.lastError().text();
        return std::nullopt;
    }
    query.addBindValue(userId);
    query.addBindValue(todayIso);
    query.addBindValue(todayIso);
    if (!query.exec()) {
        error = query.lastError().text();
        return std::nullopt;
    }
    query.finish();

    if (!query.prepare(QStringLiteral(
            "SELECT n.notification_id, s.name, s.price_minor, s.currency, s.next_payment_date, n.is_read "
            "FROM notifications n JOIN subscriptions s ON s.subscription_id = n.subscription_id "
            "WHERE s.user_id = ? AND s.is_active = 1 AND s.next_payment_date BETWEEN ? AND date(?, '+3 days') "
            "AND n.reminder_date = date(s.next_payment_date, '-3 days') "
            "ORDER BY n.is_read, s.next_payment_date, n.notification_id"))) {
        error = query.lastError().text();
        return std::nullopt;
    }
    query.addBindValue(userId);
    query.addBindValue(todayIso);
    query.addBindValue(todayIso);
    if (!query.exec()) {
        error = query.lastError().text();
        return std::nullopt;
    }

    QList<PaymentReminder> reminders;
    while (query.next()) {
        PaymentReminder reminder;
        reminder.id = query.value(0).toLongLong();
        reminder.subscriptionName = query.value(1).toString();
        reminder.priceMinor = query.value(2).toLongLong();
        reminder.currency = query.value(3).toString();
        reminder.paymentDate = QDate::fromString(query.value(4).toString(), Qt::ISODate);
        reminder.read = query.value(5).toBool();
        reminders.append(reminder);
    }
    if (query.lastError().isValid()) {
        error = query.lastError().text();
        return std::nullopt;
    }
    return reminders;
}

bool subtrack::markReminderRead(const QSqlDatabase &database, qint64 userId, qint64 reminderId, QString &error)
{
    if (!checkConnection(database, error))
        return false;

    QSqlQuery query(database);
    if (!query.prepare(QStringLiteral(
            "UPDATE notifications SET is_read = 1 WHERE notification_id = ? "
            "AND subscription_id IN (SELECT subscription_id FROM subscriptions WHERE user_id = ?)"))) {
        error = query.lastError().text();
        return false;
    }
    query.addBindValue(reminderId);
    query.addBindValue(userId);
    if (!query.exec()) {
        error = query.lastError().text();
        return false;
    }
    if (query.numRowsAffected() != 1) {
        error = QStringLiteral("Напоминание больше недоступно.");
        return false;
    }
    return true;
}
