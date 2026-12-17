#include "auth.h"
#include "database.h"
#include "expenses.h"
#include "notifications.h"
#include "subscriptions.h"
#include "ui/expenses_page.h"
#include "ui/main_window.h"
#include "ui/subscription_dialog.h"
#include "ui/widgets.h"

#include <QApplication>
#include <QComboBox>
#include <QDateEdit>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTextStream>
#include <QUuid>
#include <QtCore/qt_windows.h>

namespace {

using subtrack::BillingPeriod;
using subtrack::Subscription;

const QString login = QStringLiteral("demo");
const QString password = QStringLiteral("subtrack-test-password");
const QDate today(2026, 3, 10);

// Каждый сценарий SQLite получает свой временный файл и соединение.
class TestDatabase final {
public:
    TestDatabase()
        : connectionName(QStringLiteral("subtrack-test-") + QUuid::createUuid().toString(QUuid::WithoutBraces))
        , database(QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName))
    {
    }

    ~TestDatabase()
    {
        database.close();
        database = QSqlDatabase();
        QSqlDatabase::removeDatabase(connectionName);
    }

    bool open(QString &error)
    {
        if (!directory.isValid()) {
            error = directory.errorString();
            return false;
        }
        return subtrack::openDatabase(database, path(), error);
    }

    QString path() const
    {
        return directory.filePath(QStringLiteral("subtrack-test.sqlite"));
    }

    QSqlDatabase &connection()
    {
        return database;
    }

private:
    QTemporaryDir directory;
    const QString connectionName;
    QSqlDatabase database;
};

Subscription subscription(qint64 priceMinor = 3000, BillingPeriod period = BillingPeriod::Monthly)
{
    Subscription item;
    item.name = QStringLiteral("Видео");
    item.category = QStringLiteral("Медиа");
    item.priceMinor = priceMinor;
    item.currency = QStringLiteral("RUB");
    item.period = period;
    item.nextPayment = today;
    return item;
}

// Нажимаем ту кнопку, которую пользователь видит в открытой форме.
bool clickButton(QWidget &parent, const QString &text)
{
    for (auto *button : parent.findChildren<QPushButton *>()) {
        if (button->text() == text && button->isVisible() && button->isEnabled()) {
            button->click();
            return true;
        }
    }
    return false;
}

struct GroupResult {
    const char *prefix;
    const char *label;
    int passed = 0;
    int total = 0;
};

} // namespace

class SubTrackTests final : public QObject {
    Q_OBJECT

public:
    void printSummary(QTextStream &output) const;

private slots:
    void authAcceptsCorrectPassword();
    void authRejectsIncorrectPassword();
    void registrationCreatesAccount();
    void registrationRejectsDuplicate();
    void databaseCreatesSchema();
    void databasePersistsSubscription();
    void interfaceShowsSubscriptionsAfterLogin();
    void interfaceAddsSubscription();
    void interfaceUpdatesExpenseScenario();
    void subscriptionsManageLifecycle();
    void subscriptionsRejectNegativePrice();
    void calculatorTotalsByCurrency();
    void calculatorExcludesTwoSubscriptions();
    void remindersShowsUpcomingPayments();
    void remindersSavesReadStatus();
    void cleanup();

private:
    GroupResult groups[7]{
        {"auth", "Авторизация"},
        {"registration", "Регистрация"},
        {"database", "База данных"},
        {"interface", "Интерфейс"},
        {"subscriptions", "Подписки"},
        {"calculator", "Калькулятор"},
        {"reminders", "Уведомления"},
    };
};

// AUTH-01. Правильный пароль возвращает ID зарегистрированного пользователя.
void SubTrackTests::authAcceptsCorrectPassword()
{
    TestDatabase fixture;
    QString error;
    QVERIFY2(fixture.open(error), qPrintable(error));
    const auto &database = fixture.connection();

    const auto userId = subtrack::registerUser(database, login, password, error);
    QVERIFY2(userId > 0, qPrintable(error));
    QCOMPARE(subtrack::authenticateUser(database, login, password, error), userId);
    QVERIFY(error.isEmpty());
}

// AUTH-02. Неверный пароль отклоняется.
void SubTrackTests::authRejectsIncorrectPassword()
{
    TestDatabase fixture;
    QString error;
    QVERIFY2(fixture.open(error), qPrintable(error));
    const auto &database = fixture.connection();

    QVERIFY2(subtrack::registerUser(database, login, password, error) > 0, qPrintable(error));
    QCOMPARE(subtrack::authenticateUser(database, login, QStringLiteral("wrong-password"), error), qint64{0});
    QCOMPARE(error, QStringLiteral("Неверный логин или пароль."));
}

// REG-01. Регистрация записывает аккаунт с хешем пароля.
void SubTrackTests::registrationCreatesAccount()
{
    TestDatabase fixture;
    QString error;
    QVERIFY2(fixture.open(error), qPrintable(error));
    const auto &database = fixture.connection();

    const auto userId = subtrack::registerUser(database, login, password, error);
    QVERIFY2(userId > 0, qPrintable(error));

    QSqlQuery query(database);
    QVERIFY(query.prepare(QStringLiteral("SELECT login, password_hash FROM users WHERE user_id = ?")));
    query.addBindValue(userId);
    QVERIFY2(query.exec(), qPrintable(query.lastError().text()));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toString(), login);
    const auto hash = query.value(1).toString();
    QVERIFY(hash.startsWith(QStringLiteral("pbkdf2-sha256$")));
    QVERIFY(!hash.contains(password));
}

// REG-02. Повторный логин отклоняется, в базе остаётся один аккаунт.
void SubTrackTests::registrationRejectsDuplicate()
{
    TestDatabase fixture;
    QString error;
    QVERIFY2(fixture.open(error), qPrintable(error));
    const auto &database = fixture.connection();

    QVERIFY2(subtrack::registerUser(database, login, password, error) > 0, qPrintable(error));
    QCOMPARE(subtrack::registerUser(database, login, QStringLiteral("other-password"), error), qint64{0});
    QCOMPARE(error, QStringLiteral("Такой логин уже занят."));

    QSqlQuery query(database);
    QVERIFY2(query.exec(QStringLiteral("SELECT COUNT(*) FROM users")), qPrintable(query.lastError().text()));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toInt(), 1);
}

// DB-01. Новый файл содержит три таблицы и включает проверку внешних ключей.
void SubTrackTests::databaseCreatesSchema()
{
    TestDatabase fixture;
    QString error;
    QVERIFY2(fixture.open(error), qPrintable(error));
    QVERIFY(QFileInfo::exists(fixture.path()));

    auto tables = fixture.connection().tables();
    tables.sort();
    const QStringList expected{QStringLiteral("notifications"), QStringLiteral("subscriptions"),
                               QStringLiteral("users")};
    QCOMPARE(tables, expected);

    QSqlQuery query(fixture.connection());
    QVERIFY2(query.exec(QStringLiteral("PRAGMA foreign_keys")), qPrintable(query.lastError().text()));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toInt(), 1);
}

// DB-02. Записанная подписка доступна после повторного открытия файла.
void SubTrackTests::databasePersistsSubscription()
{
    TestDatabase fixture;
    QString error;
    QVERIFY2(fixture.open(error), qPrintable(error));
    auto &database = fixture.connection();
    const auto userId = subtrack::registerUser(database, login, password, error);
    QVERIFY2(userId > 0, qPrintable(error));

    const auto item = subscription();
    QVERIFY2(subtrack::addSubscription(database, userId, item, error), qPrintable(error));
    database.close();
    QVERIFY2(fixture.open(error), qPrintable(error));

    const auto saved = subtrack::loadSubscriptions(database, userId, error);
    QVERIFY2(saved.has_value(), qPrintable(error));
    QCOMPARE(saved->size(), 1);
    QCOMPARE(saved->first().name, item.name);
    QCOMPARE(saved->first().priceMinor, item.priceMinor);
}

// UI-01. После входа список показывает обновлённую дату активной подписки.
void SubTrackTests::interfaceShowsSubscriptionsAfterLogin()
{
    TestDatabase fixture;
    QString error;
    QVERIFY2(fixture.open(error), qPrintable(error));
    const auto &database = fixture.connection();
    const auto userId = subtrack::registerUser(database, login, password, error);
    QVERIFY2(userId > 0, qPrintable(error));
    auto item = subscription();
    item.nextPayment = QDate::currentDate().addDays(-1);
    const QDate expectedPayment = item.nextPayment.addMonths(1);
    QVERIFY2(subtrack::addSubscription(database, userId, item, error), qPrintable(error));

    subtrack::ui::MainWindow window(database);
    window.show();
    auto *loginInput = window.findChild<QLineEdit *>(QStringLiteral("loginInput"));
    auto *passwordInput = window.findChild<QLineEdit *>(QStringLiteral("passwordInput"));
    auto *table = window.findChild<QTableWidget *>(QStringLiteral("subscriptionsTable"));
    QVERIFY(loginInput && passwordInput && table);
    QVERIFY(loginInput->isVisible());
    QVERIFY(!table->isVisible());

    loginInput->setText(login);
    passwordInput->setText(password);
    QVERIFY(clickButton(window, QStringLiteral("Войти")));
    QVERIFY(table->isVisible());
    QCOMPARE(table->rowCount(), 1);
    QVERIFY(table->item(0, 4));
    QCOMPARE(table->item(0, 4)->text(), expectedPayment.toString(QStringLiteral("dd.MM.yyyy")));

    const auto items = subtrack::loadSubscriptions(database, userId, error);
    QVERIFY2(items.has_value(), qPrintable(error));
    QCOMPARE(items->size(), 1);
    QCOMPARE(items->first().nextPayment, expectedPayment);
}

// UI-02. Форма передаёт введённые поля подписки в SQLite.
void SubTrackTests::interfaceAddsSubscription()
{
    TestDatabase fixture;
    QString error;
    QVERIFY2(fixture.open(error), qPrintable(error));
    const auto &database = fixture.connection();
    const auto userId = subtrack::registerUser(database, login, password, error);
    QVERIFY2(userId > 0, qPrintable(error));

    subtrack::ui::SubscriptionDialog dialog(database, userId, nullptr, nullptr);
    dialog.show();

    auto *name = dialog.findChild<QLineEdit *>(QStringLiteral("subscriptionName"));
    auto *amount = dialog.findChild<QLineEdit *>(QStringLiteral("subscriptionAmount"));
    auto *category = dialog.findChild<QComboBox *>(QStringLiteral("subscriptionCategory"));
    auto *currency = dialog.findChild<QComboBox *>(QStringLiteral("subscriptionCurrency"));
    auto *period = dialog.findChild<QComboBox *>(QStringLiteral("subscriptionPeriod"));
    auto *date = dialog.findChild<QDateEdit *>(QStringLiteral("nextPaymentDate"));
    QVERIFY(name && amount && category && currency && period && date);

    name->setText(QStringLiteral("Музыка"));
    amount->setText(QStringLiteral("199,90"));
    category->setCurrentText(QStringLiteral("Медиа"));
    currency->setCurrentText(QStringLiteral("USD"));
    period->setCurrentText(QStringLiteral("Ежегодно"));
    date->setDate(today);
    QVERIFY(clickButton(dialog, QStringLiteral("Сохранить")));
    QCOMPARE(dialog.result(), int(QDialog::Accepted));

    const auto saved = subtrack::loadSubscriptions(database, userId, error);
    QVERIFY2(saved.has_value(), qPrintable(error));
    QCOMPARE(saved->size(), 1);
    const auto &item = saved->first();
    QCOMPARE(item.name, QStringLiteral("Музыка"));
    QCOMPARE(item.priceMinor, qint64{19990});
    QCOMPARE(item.category, QStringLiteral("Медиа"));
    QCOMPARE(item.currency, QStringLiteral("USD"));
    QCOMPARE(item.period, BillingPeriod::Yearly);
    QCOMPARE(item.nextPayment, today);
}

// UI-03. Снятие галочки пересчитывает сумму сценария.
void SubTrackTests::interfaceUpdatesExpenseScenario()
{
    auto monthly = subscription();
    monthly.id = 1;
    auto annual = subscription(12000, BillingPeriod::Yearly);
    annual.id = 2;
    annual.name = QStringLiteral("Хранилище");

    subtrack::ui::ExpensesPage page(nullptr);
    page.show();
    page.setSubscriptions({monthly, annual});
    auto *choices = page.findChild<QTableWidget *>(QStringLiteral("expenseChoices"));
    auto *monthlyTotal = page.findChild<QLabel *>(QStringLiteral("scenarioMonthly"));
    auto *annualTotal = page.findChild<QLabel *>(QStringLiteral("scenarioAnnual"));
    QVERIFY(choices && monthlyTotal && annualTotal);
    QCOMPARE(choices->rowCount(), 2);
    QCOMPARE(monthlyTotal->text(), QStringLiteral("40,00 ₽"));

    choices->setCurrentCell(1, 0);
    QTest::keyClick(choices, Qt::Key_Space);
    QCOMPARE(monthlyTotal->text(), QStringLiteral("30,00 ₽"));
    QCOMPARE(annualTotal->text(), QStringLiteral("360,00 ₽"));
}

// SUB-01. Проверяем создание записи, редактирование и удаление.
void SubTrackTests::subscriptionsManageLifecycle()
{
    TestDatabase fixture;
    QString error;
    QVERIFY2(fixture.open(error), qPrintable(error));
    const auto &database = fixture.connection();
    const auto userId = subtrack::registerUser(database, login, password, error);
    QVERIFY2(userId > 0, qPrintable(error));

    QVERIFY2(subtrack::addSubscription(database, userId, subscription(), error), qPrintable(error));
    auto items = subtrack::loadSubscriptions(database, userId, error);
    QVERIFY2(items.has_value(), qPrintable(error));
    QCOMPARE(items->size(), 1);

    auto item = items->first();
    item.name = QStringLiteral("Хранилище");
    item.priceMinor = 12000;
    item.period = BillingPeriod::Yearly;
    QVERIFY2(subtrack::updateSubscription(database, userId, item, error), qPrintable(error));

    items = subtrack::loadSubscriptions(database, userId, error);
    QVERIFY2(items.has_value(), qPrintable(error));
    QCOMPARE(items->size(), 1);
    QCOMPARE(items->first().id, item.id);
    QCOMPARE(items->first().name, item.name);
    QCOMPARE(items->first().priceMinor, item.priceMinor);
    QCOMPARE(items->first().period, item.period);

    QVERIFY2(subtrack::deleteSubscription(database, userId, item.id, error), qPrintable(error));
    items = subtrack::loadSubscriptions(database, userId, error);
    QVERIFY2(items.has_value(), qPrintable(error));
    QVERIFY(items->isEmpty());
}

// SUB-02. Отрицательная стоимость не допускается при сохранении.
void SubTrackTests::subscriptionsRejectNegativePrice()
{
    TestDatabase fixture;
    QString error;
    QVERIFY2(fixture.open(error), qPrintable(error));
    const auto &database = fixture.connection();
    const auto userId = subtrack::registerUser(database, login, password, error);
    QVERIFY2(userId > 0, qPrintable(error));

    QVERIFY(!subtrack::addSubscription(database, userId, subscription(-1), error));
    QVERIFY(!error.isEmpty());
    const auto items = subtrack::loadSubscriptions(database, userId, error);
    QVERIFY2(items.has_value(), qPrintable(error));
    QVERIFY(items->isEmpty());
}

// CALC-01. Месячные и годовые платежи суммируются отдельно по валютам.
void SubTrackTests::calculatorTotalsByCurrency()
{
    auto foreign = subscription(500);
    foreign.currency = QStringLiteral("USD");
    const auto totals = subtrack::calculateExpenses({subscription(), subscription(12000, BillingPeriod::Yearly),
                                                    foreign}, {});
    QVERIFY(totals.has_value());
    QCOMPARE(totals->size(), 2);
    const auto rub = totals->value(QStringLiteral("RUB"));
    QCOMPARE(rub.annualMinor, qint64{48000});
    QCOMPARE(subtrack::monthlyAverage(rub.annualMinor), qint64{4000});
    QCOMPARE(totals->value(QStringLiteral("USD")).annualMinor, qint64{6000});
}

// CALC-02. Исключение двух подписок меняет только сумму сценария.
void SubTrackTests::calculatorExcludesTwoSubscriptions()
{
    auto first = subscription();
    first.id = 1;
    auto second = subscription(12000, BillingPeriod::Yearly);
    second.id = 2;
    auto third = subscription(1000);
    third.id = 3;

    const auto totals = subtrack::calculateExpenses({first, second, third}, {1, 3});
    QVERIFY(totals.has_value());
    const auto rub = totals->value(QStringLiteral("RUB"));
    QCOMPARE(rub.annualMinor, qint64{60000});
    QCOMPARE(rub.scenarioAnnualMinor, qint64{12000});
    QCOMPARE(subtrack::monthlyAverage(rub.scenarioAnnualMinor), qint64{1000});
}

// NOT-01. Напоминание создаётся для платежа в пределах трёх дней.
void SubTrackTests::remindersShowsUpcomingPayments()
{
    TestDatabase fixture;
    QString error;
    QVERIFY2(fixture.open(error), qPrintable(error));
    const auto &database = fixture.connection();
    const auto userId = subtrack::registerUser(database, login, password, error);
    QVERIFY2(userId > 0, qPrintable(error));

    auto nearPayment = subscription();
    nearPayment.nextPayment = today.addDays(3);
    auto laterPayment = subscription();
    laterPayment.name = QStringLiteral("Хранилище");
    laterPayment.nextPayment = today.addDays(4);
    QVERIFY2(subtrack::addSubscription(database, userId, nearPayment, error), qPrintable(error));
    QVERIFY2(subtrack::addSubscription(database, userId, laterPayment, error), qPrintable(error));

    const auto reminders = subtrack::loadReminders(database, userId, today, error);
    QVERIFY2(reminders.has_value(), qPrintable(error));
    QCOMPARE(reminders->size(), 1);
    QCOMPARE(reminders->first().subscriptionName, nearPayment.name);
    QCOMPARE(reminders->first().paymentDate, nearPayment.nextPayment);
    QVERIFY(!reminders->first().read);
}

// NOT-02. Отметка о прочтении сохраняется при повторной загрузке.
void SubTrackTests::remindersSavesReadStatus()
{
    TestDatabase fixture;
    QString error;
    QVERIFY2(fixture.open(error), qPrintable(error));
    const auto &database = fixture.connection();
    const auto userId = subtrack::registerUser(database, login, password, error);
    QVERIFY2(userId > 0, qPrintable(error));

    QVERIFY2(subtrack::addSubscription(database, userId, subscription(), error), qPrintable(error));
    const auto initial = subtrack::loadReminders(database, userId, today, error);
    QVERIFY2(initial.has_value(), qPrintable(error));
    QCOMPARE(initial->size(), 1);
    QVERIFY(!initial->first().read);
    const auto reminderId = initial->first().id;

    QVERIFY2(subtrack::markReminderRead(database, userId, reminderId, error), qPrintable(error));
    const auto saved = subtrack::loadReminders(database, userId, today, error);
    QVERIFY2(saved.has_value(), qPrintable(error));
    QCOMPARE(saved->size(), 1);
    QCOMPARE(saved->first().id, reminderId);
    QVERIFY(saved->first().read);
}

// Qt Test вызывает cleanup после каждой проверки, в том числе при ошибке.
void SubTrackTests::cleanup()
{
    const QByteArray name(QTest::currentTestFunction());
    for (auto &group : groups) {
        if (name.startsWith(group.prefix)) {
            ++group.total;
            if (!QTest::currentTestFailed())
                ++group.passed;
            return;
        }
    }
    QFAIL("Для сценария не указана группа.");
}

void SubTrackTests::printSummary(QTextStream &output) const
{
    int passed = 0;
    int total = 0;
    for (const auto &group : groups) {
        output << group.label << ' ' << group.passed << '/' << group.total << '\n';
        passed += group.passed;
        total += group.total;
    }
    output << "Итого " << passed << '/' << total << Qt::endl;
}

int main(int argc, char *argv[])
{
    qunsetenv("QT_PLUGIN_PATH");
    qunsetenv("QT_QPA_PLATFORM_PLUGIN_PATH");
    qputenv("QT_QPA_PLATFORM", "offscreen");
    const auto windowsDir = qEnvironmentVariable("SystemRoot");
    qputenv("QT_QPA_FONTDIR", QFile::encodeName(QDir(windowsDir).filePath(QStringLiteral("Fonts"))));

    QApplication application(argc, argv);
    application.setQuitOnLastWindowClosed(false);
    subtrack::ui::applyStyle(application);

    SubTrackTests tests;
    auto arguments = application.arguments();
    const bool pause = arguments.removeAll(QStringLiteral("--no-pause")) == 0;
    if (arguments.size() > 1)
        return QTest::qExec(&tests, arguments);

    const UINT originalCodePage = GetConsoleOutputCP();
    SetConsoleOutputCP(CP_UTF8);
    QTextStream output(stdout);
    output << "SubTrack — автоматические тесты" << Qt::endl;

    // Подробности Qt Test остаются в одном журнале, в консоли выводится счёт по группам.
    const QString workingDirectory = QDir::currentPath();
    QTemporaryDir logs(QDir::temp().filePath(QStringLiteral("SubTrackTests-XXXXXX")));
    int result = 1;
    if (logs.isValid() && QDir::setCurrent(logs.path())) {
        logs.setAutoRemove(false);
        const auto logName = QStringLiteral("results.txt");
        arguments << QStringLiteral("-o") << logName;
        result = QTest::qExec(&tests, arguments);
        QDir::setCurrent(workingDirectory);

        tests.printSummary(output);
        output << "Журнал: " << QDir::toNativeSeparators(logs.filePath(logName)) << Qt::endl;
    } else {
        output << "Не удалось создать журнал во временной папке Windows." << Qt::endl;
    }

    DWORD consoleProcesses[2]{};
    if (pause && GetConsoleProcessList(consoleProcesses, 2) == 1) {
        output << "\nНажмите Enter, чтобы закрыть окно." << Qt::flush;
        QTextStream input(stdin);
        input.readLine();
    }
    if (originalCodePage != 0)
        SetConsoleOutputCP(originalCodePage);

    return result;
}

#include "subtrack_tests.moc"
