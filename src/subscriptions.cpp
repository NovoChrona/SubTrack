#include "subscriptions.h"

#include <QRegularExpression>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace {

// Проверяет, что операции будут выполняться на открытом соединении SQLite.
bool checkConnection(const QSqlDatabase &database, QString &error)
{
    error.clear();
    if (database.isOpen() && database.driverName() == QStringLiteral("QSQLITE"))
        return true;

    error = QStringLiteral("Для работы с подписками требуется открытое соединение SQLite.");
    return false;
}

// Проверяет поля подписки и одинаково подставляет их в запросы добавления и изменения.
bool bindSubscription(QSqlQuery &query, const subtrack::Subscription &subscription, QString &error)
{
    // Название и категория обязательны после удаления пробелов по краям.
    const QString name = subscription.name.trimmed();
    const QString category = subscription.category.trimmed();
    if (name.isEmpty() || category.isEmpty()) {
        error = QStringLiteral("Укажите название и категорию подписки.");
        return false;
    }
    // Цена может быть нулевой, а код валюты должен состоять из трёх заглавных букв.
    if (subscription.priceMinor < 0) {
        error = QStringLiteral("Стоимость должна быть неотрицательной.");
        return false;
    }
    static const QRegularExpression currencyPattern(QStringLiteral(R"(\A[A-Z]{3}\z)"));
    if (!currencyPattern.match(subscription.currency).hasMatch()) {
        error = QStringLiteral("Укажите трёхбуквенный код валюты.");
        return false;
    }
    // В SQLite сохраняются только известные периоды и календарные даты формата ISO.
    if (subscription.period != subtrack::BillingPeriod::Monthly && subscription.period != subtrack::BillingPeriod::Yearly) {
        error = QStringLiteral("Укажите ежемесячную или ежегодную периодичность.");
        return false;
    }
    if (!subscription.nextPayment.isValid() || subscription.nextPayment.year() < 1
        || subscription.nextPayment.year() > 9999) {
        error = QStringLiteral("Укажите корректную дату следующего платежа.");
        return false;
    }

    // Порядок значений совпадает с порядком полей в обеих SQL-командах.
    query.addBindValue(name);
    query.addBindValue(category);
    query.addBindValue(subscription.priceMinor);
    query.addBindValue(subscription.currency);
    query.addBindValue(subscription.period == subtrack::BillingPeriod::Monthly
        ? QStringLiteral("MONTHLY") : QStringLiteral("YEARLY"));
    query.addBindValue(subscription.nextPayment.toString(Qt::ISODate));
    query.addBindValue(subscription.active ? 1 : 0);
    return true;
}

// Выполняет запись и проверяет, что изменена ровно одна строка.
bool executeWrite(QSqlQuery &query, QString &error)
{
    if (!query.exec()) {
        error = query.lastError().text();
        return false;
    }
    if (query.numRowsAffected() != 1) {
        error = QStringLiteral("Подписка больше недоступна. Обновите список.");
        return false;
    }
    return true;
}

} // namespace

// Загружает активные и отключённые подписки выбранного пользователя.
std::optional<QList<subtrack::Subscription>> subtrack::loadSubscriptions(
    const QSqlDatabase &database, qint64 userId, QString &error)
{
    if (!checkConnection(database, error))
        return std::nullopt;

    // Активные подписки показываются первыми, затем действует сортировка по дате и ID.
    QSqlQuery query(database);
    if (!query.prepare(QStringLiteral(
            "SELECT subscription_id, name, category, price_minor, currency, billing_period, next_payment_date, is_active "
            "FROM subscriptions WHERE user_id = ? ORDER BY is_active DESC, next_payment_date, subscription_id"))) {
        error = query.lastError().text();
        return std::nullopt;
    }
    query.addBindValue(userId);
    if (!query.exec()) {
        error = query.lastError().text();
        return std::nullopt;
    }

    // Преобразуем значения SQLite в типы C++, включая период, дату и признак активности.
    QList<Subscription> items;
    while (query.next()) {
        Subscription item;
        item.id = query.value(0).toLongLong();
        item.name = query.value(1).toString();
        item.category = query.value(2).toString();
        item.priceMinor = query.value(3).toLongLong();
        item.currency = query.value(4).toString();
        item.period = query.value(5).toString() == QStringLiteral("MONTHLY")
            ? BillingPeriod::Monthly : BillingPeriod::Yearly;
        item.nextPayment = QDate::fromString(query.value(6).toString(), Qt::ISODate);
        item.active = query.value(7).toBool();
        items.append(item);
    }
    // Ошибка может возникнуть и во время чтения очередной строки результата.
    if (query.lastError().isValid()) {
        error = query.lastError().text();
        return std::nullopt;
    }
    return items;
}

// Добавляет подписку с ID владельца, переданным из текущего сеанса.
bool subtrack::addSubscription(
    const QSqlDatabase &database, qint64 userId, const Subscription &subscription, QString &error)
{
    if (!checkConnection(database, error))
        return false;

    QSqlQuery query(database);
    if (!query.prepare(QStringLiteral(
            "INSERT INTO subscriptions (name, category, price_minor, currency, billing_period, next_payment_date, is_active, user_id) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, ?)"))) {
        error = query.lastError().text();
        return false;
    }
    if (!bindSubscription(query, subscription, error))
        return false;

    // Владелец передаётся последним параметром после полей подписки.
    query.addBindValue(userId);
    return executeWrite(query, error);
}

// Обновляет запись только при совпадении её ID и ID владельца.
bool subtrack::updateSubscription(
    const QSqlDatabase &database, qint64 userId, const Subscription &subscription, QString &error)
{
    if (!checkConnection(database, error))
        return false;

    QSqlQuery query(database);
    if (!query.prepare(QStringLiteral(
            "UPDATE subscriptions SET name = ?, category = ?, price_minor = ?, currency = ?, "
            "billing_period = ?, next_payment_date = ?, is_active = ? WHERE user_id = ? AND subscription_id = ?"))) {
        error = query.lastError().text();
        return false;
    }
    if (!bindSubscription(query, subscription, error))
        return false;

    // Эти два параметра ограничивают область изменения одной записью пользователя.
    query.addBindValue(userId);
    query.addBindValue(subscription.id);
    return executeWrite(query, error);
}

// Удаляет подписку владельца. Связанные напоминания удаляет внешний ключ SQLite.
bool subtrack::deleteSubscription(const QSqlDatabase &database, qint64 userId, qint64 subscriptionId, QString &error)
{
    if (!checkConnection(database, error))
        return false;

    QSqlQuery query(database);
    if (!query.prepare(QStringLiteral("DELETE FROM subscriptions WHERE user_id = ? AND subscription_id = ?"))) {
        error = query.lastError().text();
        return false;
    }
    query.addBindValue(userId);
    query.addBindValue(subscriptionId);
    return executeWrite(query, error);
}
