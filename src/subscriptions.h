#pragma once

#include <QDate>
#include <QList>
#include <QString>

#include <optional>

class QSqlDatabase;

namespace subtrack {

// Допустимые периоды оплаты, которые преобразуются в MONTHLY или YEARLY при записи.
enum class BillingPeriod {
    Monthly,
    Yearly
};

// Данные подписки. ID владельца передаётся отдельно в каждую операцию с базой.
struct Subscription {
    // Идентификатор записи и поля, которые пользователь вводит в форме.
    qint64 id = 0;
    QString name;
    QString category;
    // Сумма указана в минимальных единицах валюты.
    qint64 priceMinor = 0;
    QString currency;
    // Период, дата следующего платежа и признак постоянной активности.
    BillingPeriod period = BillingPeriod::Monthly;
    QDate nextPayment;
    bool active = true;
};

// Для операций с подписками используйте соединение SQLite, настроенное
// через openDatabase() или initializeDatabase().

// Загружает подписки указанного аккаунта в порядке активности и даты оплаты.
// При ошибке loadSubscriptions возвращает std::nullopt. Если подписок нет, возвращается пустой список.
std::optional<QList<Subscription>> loadSubscriptions(const QSqlDatabase &database, qint64 userId, QString &error);

// Сохраняет ближайшую непросроченную дату для активных подписок аккаунта.
bool advanceOverduePayments(QSqlDatabase database, qint64 userId, const QDate &today, QString &error);

// Сохраняет новую подписку за указанным аккаунтом.
bool addSubscription(const QSqlDatabase &database, qint64 userId, const Subscription &subscription, QString &error);

// Сохраняет изменения подписки, проверяя принадлежность аккаунту.
bool updateSubscription(const QSqlDatabase &database, qint64 userId, const Subscription &subscription, QString &error);

// Удаляет указанную подписку, если она принадлежит аккаунту.
bool deleteSubscription(const QSqlDatabase &database, qint64 userId, qint64 subscriptionId, QString &error);

} // namespace subtrack
