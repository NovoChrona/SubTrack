#include "test_database.h"
#include "auth.h"
#include "notifications.h"
#include "subscriptions.h"

#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QTest>
#include <QVariant>

#include <memory>

Q_DECLARE_METATYPE(subtrack::Subscription)

namespace {

using subtrack::BillingPeriod;
using subtrack::Subscription;

const QString login = QStringLiteral("demo");
const QString password = QStringLiteral("subtrack-test-password");
const QDate today(2026, 3, 10);

Subscription subscription(const QString &name, const QDate &date = today, bool active = true)
{
    Subscription item;
    item.name = name;
    item.category = QStringLiteral("Медиа");
    item.priceMinor = 29990;
    item.currency = QStringLiteral("RUB");
    item.nextPayment = date;
    item.active = active;
    return item;
}

} // namespace

class StorageTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void initializesSchema();
    void registersAndAuthenticatesAfterReopen();
    void rejectsEmptyRegistration_data();
    void rejectsEmptyRegistration();
    void rejectsDuplicateLogin();
    void rejectsInvalidSignIn_data();
    void rejectsInvalidSignIn();
    void subscriptionLifecycle();
    void rejectsInvalidSubscription_data();
    void rejectsInvalidSubscription();
    void protectsSubscriptionOwnership();
    void remindersUsePaymentWindow();
    void remindersPersistReadState();
    void deletionCascadesToReminders();

private:
    std::unique_ptr<TestDatabase> fixture;
};

// Qt Test создаёт чистую базу и для каждого варианта входных данных.
void StorageTest::init()
{
    fixture = std::make_unique<TestDatabase>();
    QString error;
    QVERIFY2(fixture->open(error), qPrintable(error));
}

void StorageTest::cleanup()
{
    fixture.reset();
}

// DB-01. Приложение создаёт файл со схемой и включает контроль внешних ключей.
void StorageTest::initializesSchema()
{
    QVERIFY(QFileInfo::exists(fixture->path()));
    auto tables = fixture->connection().tables();
    tables.sort();
    const QStringList expected{QStringLiteral("notifications"), QStringLiteral("subscriptions"), QStringLiteral("users")};
    QCOMPARE(tables, expected);

    QSqlQuery query(fixture->connection());
    QVERIFY2(query.exec(QStringLiteral("PRAGMA user_version")), qPrintable(query.lastError().text()));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toInt(), 1);
    QVERIFY2(query.exec(QStringLiteral("PRAGMA foreign_keys")), qPrintable(query.lastError().text()));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toInt(), 1);
}

// AUTH-01. Проверяем запись аккаунта, формат хеша и вход после повторного открытия файла.
void StorageTest::registersAndAuthenticatesAfterReopen()
{
    auto &database = fixture->connection();
    QString error;
    const auto userId = subtrack::registerUser(database, QStringLiteral("  demo  "), password, error);
    QVERIFY2(userId > 0, qPrintable(error));
    {
        QSqlQuery account(database);
        QVERIFY(account.prepare(QStringLiteral("SELECT login, password_hash FROM users WHERE user_id = ?")));
        account.addBindValue(userId);
        QVERIFY2(account.exec(), qPrintable(account.lastError().text()));
        QVERIFY(account.next());
        QCOMPARE(account.value(0).toString(), login);
        const auto stored = account.value(1).toString();
        QVERIFY(stored.startsWith(QStringLiteral("pbkdf2-sha256$")));
        QVERIFY(!stored.contains(password));
    }

    database.close();
    QVERIFY2(fixture->open(error), qPrintable(error));
    QCOMPARE(subtrack::authenticateUser(database, login, password, error), userId);
    QVERIFY(error.isEmpty());
}

// AUTH-02. Поля проверяются до вставки аккаунта.
void StorageTest::rejectsEmptyRegistration_data()
{
    QTest::addColumn<QString>("inputLogin");
    QTest::addColumn<QString>("inputPassword");
    QTest::newRow("empty-login") << QString() << password;
    QTest::newRow("spaces-login") << QStringLiteral("  ") << password;
    QTest::newRow("empty-password") << login << QString();
}

void StorageTest::rejectsEmptyRegistration()
{
    QFETCH(QString, inputLogin);
    QFETCH(QString, inputPassword);
    QString error;
    QCOMPARE(subtrack::registerUser(fixture->connection(), inputLogin, inputPassword, error), qint64{0});
    QVERIFY(!error.isEmpty());

    QSqlQuery query(fixture->connection());
    QVERIFY2(query.exec(QStringLiteral("SELECT COUNT(*) FROM users")), qPrintable(query.lastError().text()));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toInt(), 0);
}

// AUTH-03. Повторный логин не создаёт второй аккаунт и сохраняет первый пароль.
void StorageTest::rejectsDuplicateLogin()
{
    const auto &database = fixture->connection();
    QString error;
    const auto userId = subtrack::registerUser(database, login, password, error);
    QVERIFY2(userId > 0, qPrintable(error));
    QCOMPARE(subtrack::registerUser(database, QStringLiteral(" demo "), QStringLiteral("other-password"), error),
        qint64{0});
    QCOMPARE(error, QStringLiteral("Такой логин уже занят."));
    QCOMPARE(subtrack::authenticateUser(database, login, password, error), userId);

    QSqlQuery query(database);
    QVERIFY2(query.exec(QStringLiteral("SELECT COUNT(*) FROM users")), qPrintable(query.lastError().text()));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toInt(), 1);
}

// AUTH-04. Вход отклоняет неправильный пароль и неизвестного пользователя.
void StorageTest::rejectsInvalidSignIn_data()
{
    QTest::addColumn<QString>("inputLogin");
    QTest::addColumn<QString>("inputPassword");
    QTest::newRow("wrong-password") << login << QStringLiteral("wrong-password");
    QTest::newRow("unknown-account") << QStringLiteral("unknown") << password;
}

void StorageTest::rejectsInvalidSignIn()
{
    QFETCH(QString, inputLogin);
    QFETCH(QString, inputPassword);
    QString error;
    const auto &database = fixture->connection();
    QVERIFY2(subtrack::registerUser(database, login, password, error) > 0, qPrintable(error));
    QCOMPARE(subtrack::authenticateUser(database, inputLogin, inputPassword, error), qint64{0});
    QCOMPARE(error, QStringLiteral("Неверный логин или пароль."));
}

// SUB-01. Проверяем добавление, чтение, сохранение изменений и удаление.
void StorageTest::subscriptionLifecycle()
{
    auto &database = fixture->connection();
    QString error;
    const auto userId = subtrack::registerUser(database, login, password, error);
    QVERIFY2(userId > 0, qPrintable(error));

    const auto original = subscription(QStringLiteral("  Видео  "));
    QVERIFY2(subtrack::addSubscription(database, userId, original, error), qPrintable(error));
    const auto items = subtrack::loadSubscriptions(database, userId, error);
    QVERIFY2(items.has_value(), qPrintable(error));
    QCOMPARE(items->size(), 1);
    QCOMPARE(items->first().name, QStringLiteral("Видео"));
    QCOMPARE(items->first().priceMinor, qint64{29990});

    auto edited = items->first();
    QVERIFY(edited.id > 0);
    edited.name = QStringLiteral("Хранилище");
    edited.category = QStringLiteral("Работа");
    edited.priceMinor = 120000;
    edited.currency = QStringLiteral("USD");
    edited.period = BillingPeriod::Yearly;
    edited.nextPayment = today.addMonths(1);
    edited.active = false;
    QVERIFY2(subtrack::updateSubscription(database, userId, edited, error), qPrintable(error));

    // Закрываем соединение, чтобы подтвердить сохранение в файле.
    database.close();
    QVERIFY2(fixture->open(error), qPrintable(error));
    const auto saved = subtrack::loadSubscriptions(database, userId, error);
    QVERIFY2(saved.has_value(), qPrintable(error));
    QCOMPARE(saved->size(), 1);
    const auto &record = saved->first();
    QCOMPARE(record.id, edited.id);
    QCOMPARE(record.name, edited.name);
    QCOMPARE(record.category, edited.category);
    QCOMPARE(record.priceMinor, edited.priceMinor);
    QCOMPARE(record.currency, edited.currency);
    QCOMPARE(record.period, edited.period);
    QCOMPARE(record.nextPayment, edited.nextPayment);
    QCOMPARE(record.active, false);

    QVERIFY2(subtrack::deleteSubscription(database, userId, edited.id, error), qPrintable(error));
    const auto afterDeletion = subtrack::loadSubscriptions(database, userId, error);
    QVERIFY2(afterDeletion.has_value(), qPrintable(error));
    QVERIFY(afterDeletion->isEmpty());
}

// SUB-02. Каждый вариант содержит одну ошибку в поле.
void StorageTest::rejectsInvalidSubscription_data()
{
    QTest::addColumn<Subscription>("item");
    const auto valid = subscription(QStringLiteral("Видео"));
    auto invalid = valid;
    invalid.name = QStringLiteral(" ");
    QTest::newRow("empty-name") << invalid;
    invalid = valid;
    invalid.category.clear();
    QTest::newRow("empty-category") << invalid;
    invalid = valid;
    invalid.priceMinor = -1;
    QTest::newRow("negative-price") << invalid;
    invalid = valid;
    invalid.currency = QStringLiteral("RU");
    QTest::newRow("invalid-currency") << invalid;
    invalid = valid;
    invalid.period = static_cast<BillingPeriod>(42);
    QTest::newRow("invalid-period") << invalid;
    invalid = valid;
    invalid.nextPayment = QDate();
    QTest::newRow("invalid-date") << invalid;
}

void StorageTest::rejectsInvalidSubscription()
{
    QFETCH(Subscription, item);
    const auto &database = fixture->connection();
    QString error;
    const auto userId = subtrack::registerUser(database, login, password, error);
    QVERIFY2(userId > 0, qPrintable(error));
    QVERIFY(!subtrack::addSubscription(database, userId, item, error));
    QVERIFY(!error.isEmpty());
    const auto items = subtrack::loadSubscriptions(database, userId, error);
    QVERIFY2(items.has_value(), qPrintable(error));
    QVERIFY(items->isEmpty());
}

// SUB-03. Каждый аккаунт видит и меняет только свои подписки.
void StorageTest::protectsSubscriptionOwnership()
{
    const auto &database = fixture->connection();
    QString error;
    const auto owner = subtrack::registerUser(database, login, password, error);
    QVERIFY2(owner > 0, qPrintable(error));
    const auto other = subtrack::registerUser(database, QStringLiteral("other"), password, error);
    QVERIFY2(other > 0, qPrintable(error));
    QVERIFY2(subtrack::addSubscription(database, owner, subscription(QStringLiteral("Видео")), error), qPrintable(error));
    QVERIFY2(subtrack::addSubscription(database, other, subscription(QStringLiteral("Музыка")), error), qPrintable(error));

    const auto otherItems = subtrack::loadSubscriptions(database, other, error);
    QVERIFY2(otherItems.has_value(), qPrintable(error));
    QCOMPARE(otherItems->size(), 1);
    QCOMPARE(otherItems->first().name, QStringLiteral("Музыка"));
    const auto ownerItems = subtrack::loadSubscriptions(database, owner, error);
    QVERIFY2(ownerItems.has_value(), qPrintable(error));
    QCOMPARE(ownerItems->size(), 1);

    auto changed = ownerItems->first();
    changed.name = QStringLiteral("Изменённая запись");
    QVERIFY(!subtrack::updateSubscription(database, other, changed, error));
    QVERIFY(!subtrack::deleteSubscription(database, other, changed.id, error));
    const auto after = subtrack::loadSubscriptions(database, owner, error);
    QVERIFY2(after.has_value(), qPrintable(error));
    QCOMPARE(after->size(), 1);
    QCOMPARE(after->first().name, QStringLiteral("Видео"));
}

// NOT-01. Обе границы окна включены, учитываются активность и владелец.
void StorageTest::remindersUsePaymentWindow()
{
    const auto &database = fixture->connection();
    QString error;
    const auto owner = subtrack::registerUser(database, login, password, error);
    QVERIFY2(owner > 0, qPrintable(error));
    const auto other = subtrack::registerUser(database, QStringLiteral("other"), password, error);
    QVERIFY2(other > 0, qPrintable(error));

    const QList<Subscription> items{
        subscription(QStringLiteral("Вчера"), today.addDays(-1)),
        subscription(QStringLiteral("Сегодня"), today),
        subscription(QStringLiteral("Через три дня"), today.addDays(3)),
        subscription(QStringLiteral("Через четыре дня"), today.addDays(4)),
        subscription(QStringLiteral("Отключена"), today, false),
    };
    for (const auto &item : items)
        QVERIFY2(subtrack::addSubscription(database, owner, item, error), qPrintable(error));
    QVERIFY2(subtrack::addSubscription(database, other, subscription(QStringLiteral("Чужая")), error), qPrintable(error));

    const auto reminders = subtrack::loadReminders(database, owner, today, error);
    QVERIFY2(reminders.has_value(), qPrintable(error));
    QCOMPARE(reminders->size(), 2);
    QCOMPARE(reminders->at(0).subscriptionName, QStringLiteral("Сегодня"));
    QCOMPARE(reminders->at(0).paymentDate, today);
    QCOMPARE(reminders->at(0).read, false);
    QCOMPARE(reminders->at(1).subscriptionName, QStringLiteral("Через три дня"));
    QCOMPARE(reminders->at(1).paymentDate, today.addDays(3));
    QCOMPARE(reminders->at(1).read, false);

    QSqlQuery query(database);
    QVERIFY2(query.exec(QStringLiteral("SELECT reminder_date FROM notifications ORDER BY reminder_date")),
        qPrintable(query.lastError().text()));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toString(), today.addDays(-3).toString(Qt::ISODate));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toString(), today.toString(Qt::ISODate));
    QVERIFY(!query.next());
}

// NOT-02. Перечитывание сохраняет ID и отметку о прочтении.
void StorageTest::remindersPersistReadState()
{
    auto &database = fixture->connection();
    QString error;
    const auto owner = subtrack::registerUser(database, login, password, error);
    QVERIFY2(owner > 0, qPrintable(error));
    const auto other = subtrack::registerUser(database, QStringLiteral("other"), password, error);
    QVERIFY2(other > 0, qPrintable(error));
    QVERIFY2(subtrack::addSubscription(database, owner, subscription(QStringLiteral("Видео")), error), qPrintable(error));

    const auto initial = subtrack::loadReminders(database, owner, today, error);
    QVERIFY2(initial.has_value(), qPrintable(error));
    QCOMPARE(initial->size(), 1);
    const auto reminderId = initial->first().id;
    QVERIFY(reminderId > 0);
    QVERIFY(!subtrack::markReminderRead(database, other, reminderId, error));

    const auto refreshed = subtrack::loadReminders(database, owner, today, error);
    QVERIFY2(refreshed.has_value(), qPrintable(error));
    QCOMPARE(refreshed->size(), 1);
    QCOMPARE(refreshed->first().id, reminderId);
    QCOMPARE(refreshed->first().read, false);
    QVERIFY2(subtrack::markReminderRead(database, owner, reminderId, error), qPrintable(error));

    database.close();
    QVERIFY2(fixture->open(error), qPrintable(error));
    const auto saved = subtrack::loadReminders(database, owner, today, error);
    QVERIFY2(saved.has_value(), qPrintable(error));
    QCOMPARE(saved->size(), 1);
    QCOMPARE(saved->first().id, reminderId);
    QCOMPARE(saved->first().read, true);
}

// NOT-03. Проверяем каскад по содержимому таблицы, из которой читается напоминание.
void StorageTest::deletionCascadesToReminders()
{
    const auto &database = fixture->connection();
    QString error;
    const auto userId = subtrack::registerUser(database, login, password, error);
    QVERIFY2(userId > 0, qPrintable(error));
    QVERIFY2(subtrack::addSubscription(database, userId, subscription(QStringLiteral("Видео")), error), qPrintable(error));

    const auto items = subtrack::loadSubscriptions(database, userId, error);
    QVERIFY2(items.has_value(), qPrintable(error));
    QCOMPARE(items->size(), 1);
    const auto reminders = subtrack::loadReminders(database, userId, today, error);
    QVERIFY2(reminders.has_value(), qPrintable(error));
    QCOMPARE(reminders->size(), 1);
    QVERIFY2(subtrack::deleteSubscription(database, userId, items->first().id, error), qPrintable(error));

    QSqlQuery query(database);
    QVERIFY2(query.exec(QStringLiteral("SELECT COUNT(*) FROM notifications")), qPrintable(query.lastError().text()));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toInt(), 0);
}

QTEST_GUILESS_MAIN(StorageTest)
#include "tst_storage.moc"
