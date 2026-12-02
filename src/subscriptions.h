#pragma once

#include <QDate>
#include <QList>
#include <QString>

#include <optional>

class QSqlDatabase;

namespace subtrack {

enum class BillingPeriod {
    Monthly,
    Yearly
};

struct Subscription {
    qint64 id = 0;
    QString name;
    QString category;
    qint64 priceMinor = 0;
    QString currency;
    BillingPeriod period = BillingPeriod::Monthly;
    QDate nextPayment;
    bool active = true;
};

// Для операций с подписками используйте соединение SQLite, настроенное
// через openDatabase() или initializeDatabase().
// При ошибке loadSubscriptions возвращает std::nullopt. Если подписок нет, возвращается пустой список.
std::optional<QList<Subscription>> loadSubscriptions(const QSqlDatabase &database, qint64 userId, QString &error);
bool addSubscription(const QSqlDatabase &database, qint64 userId, const Subscription &subscription, QString &error);
bool updateSubscription(const QSqlDatabase &database, qint64 userId, const Subscription &subscription, QString &error);
bool deleteSubscription(const QSqlDatabase &database, qint64 userId, qint64 subscriptionId, QString &error);

} // namespace subtrack
