#include "test_database.h"
#include "auth.h"
#include "notifications.h"
#include "subscriptions.h"
#include "ui/expenses_page.h"
#include "ui/main_window.h"
#include "ui/subscription_dialog.h"
#include "ui/widgets.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QTableWidget>
#include <QTest>
#include <QTimer>

#include <algorithm>
#include <memory>

namespace {

using subtrack::BillingPeriod;
using subtrack::Subscription;
using subtrack::ui::MainWindow;
using subtrack::ui::SubscriptionDialog;

const QString login = QStringLiteral("demo-ui");
const QString password = QStringLiteral("subtrack-test-password");

Subscription subscription(qint64 id, const QString &name, qint64 price, const QDate &date)
{
    Subscription item;
    item.id = id;
    item.name = name;
    item.category = name;
    item.priceMinor = price;
    item.currency = QStringLiteral("RUB");
    item.nextPayment = date;
    return item;
}

QPushButton *visibleButton(QWidget &parent, const QString &text)
{
    for (auto *button : parent.findChildren<QPushButton *>()) {
        if (button->isVisible() && button->text() == text)
            return button;
    }
    return nullptr;
}

bool clickButton(QWidget &parent, const QString &text)
{
    auto *button = visibleButton(parent, text);
    if (!button || !button->isEnabled())
        return false;
    button->click();
    return true;
}

bool showsLabel(const QWidget &parent, const QString &text)
{
    const auto labels = parent.findChildren<QLabel *>();
    return std::any_of(labels.cbegin(), labels.cend(), [&text](const QLabel *label) {
        return label->isVisible() && label->text() == text;
    });
}

bool signIn(MainWindow &window)
{
    auto *loginInput = window.findChild<QLineEdit *>(QStringLiteral("loginInput"));
    auto *passwordInput = window.findChild<QLineEdit *>(QStringLiteral("passwordInput"));
    if (!loginInput || !passwordInput)
        return false;
    loginInput->setText(login);
    passwordInput->setText(password);
    return clickButton(window, QStringLiteral("Войти"));
}

// Подтверждение открывается через exec(). Таймер нажимает кнопку внутри его цикла событий.
bool chooseDeletion(MainWindow &window, const QString &choice)
{
    auto *remove = visibleButton(window, QStringLiteral("Удалить"));
    if (!remove || !remove->isEnabled())
        return false;

    bool chosen = false;
    QTimer timer;
    timer.setSingleShot(true);
    QObject::connect(&timer, &QTimer::timeout, &window, [&window, &choice, &chosen] {
        auto *prompt = window.findChild<QMessageBox *>();
        if (!prompt)
            return;
        chosen = clickButton(*prompt, choice);
        if (!chosen)
            prompt->reject();
    });
    timer.start(0);
    remove->click();
    return chosen;
}

} // namespace

class UiTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void registrationAndSignIn();
    void subscriptionForm();
    void deletionConfirmation();
    void calculatorScenarioAndCurrency();
    void notificationReadAction();
    void readableDropDowns();

private:
    std::unique_ptr<TestDatabase> fixture;
};

void UiTest::init()
{
    subtrack::ui::applyStyle(*qApp);
    fixture = std::make_unique<TestDatabase>();
    QString error;
    QVERIFY2(fixture->open(error), qPrintable(error));
}

void UiTest::cleanup()
{
    fixture.reset();
}

// UI-01. Ошибки остаются на форме, успешный вход показывает подписки.
void UiTest::registrationAndSignIn()
{
    MainWindow window(fixture->connection());
    window.show();
    auto *loginInput = window.findChild<QLineEdit *>(QStringLiteral("loginInput"));
    auto *passwordInput = window.findChild<QLineEdit *>(QStringLiteral("passwordInput"));
    auto *confirmation = window.findChild<QLineEdit *>(QStringLiteral("confirmationInput"));
    auto *subscriptions = window.findChild<QTableWidget *>(QStringLiteral("subscriptionsTable"));
    QVERIFY(loginInput && passwordInput && confirmation && subscriptions);
    QVERIFY(loginInput->isVisible());
    QVERIFY(!confirmation->isVisible());
    QVERIFY(!subscriptions->isVisible());

    QVERIFY(clickButton(window, QStringLiteral("Войти")));
    QVERIFY(showsLabel(window, QStringLiteral("Заполните логин и пароль.")));
    QVERIFY(clickButton(window, QStringLiteral("Нет аккаунта? Зарегистрироваться")));
    QVERIFY(confirmation->isVisible());
    loginInput->setText(login);
    passwordInput->setText(password);
    confirmation->setText(QStringLiteral("different"));
    QVERIFY(clickButton(window, QStringLiteral("Зарегистрироваться")));
    QVERIFY(showsLabel(window, QStringLiteral("Пароли должны совпадать.")));
    QVERIFY(!subscriptions->isVisible());

    confirmation->setText(password);
    QVERIFY(clickButton(window, QStringLiteral("Зарегистрироваться")));
    QVERIFY(subscriptions->isVisible());
    QVERIFY(clickButton(window, QStringLiteral("Выйти")));
    QVERIFY(loginInput->isVisible());
    QVERIFY(passwordInput->text().isEmpty());
    QVERIFY(!subscriptions->isVisible());

    loginInput->setText(login);
    passwordInput->setText(QStringLiteral("incorrect"));
    QVERIFY(clickButton(window, QStringLiteral("Войти")));
    QVERIFY(showsLabel(window, QStringLiteral("Неверный логин или пароль.")));
    QVERIFY(!subscriptions->isVisible());
    QVERIFY(signIn(window));
    QVERIFY(subscriptions->isVisible());
}

// UI-02. Проверяем ошибочный ввод суммы, сохранение и предварительное заполнение формы.
void UiTest::subscriptionForm()
{
    const auto &database = fixture->connection();
    QString error;
    const auto userId = subtrack::registerUser(database, login, password, error);
    QVERIFY2(userId > 0, qPrintable(error));
    SubscriptionDialog add(database, userId, nullptr, nullptr);
    add.show();

    auto *name = add.findChild<QLineEdit *>(QStringLiteral("subscriptionName"));
    auto *amount = add.findChild<QLineEdit *>(QStringLiteral("subscriptionAmount"));
    auto *category = add.findChild<QComboBox *>(QStringLiteral("subscriptionCategory"));
    auto *currency = add.findChild<QComboBox *>(QStringLiteral("subscriptionCurrency"));
    auto *period = add.findChild<QComboBox *>(QStringLiteral("subscriptionPeriod"));
    auto *date = add.findChild<QDateEdit *>(QStringLiteral("nextPaymentDate"));
    QVERIFY(name && amount && category && currency && period && date);
    name->setText(QStringLiteral("Видео"));
    category->setCurrentText(QStringLiteral("Медиа"));
    currency->setCurrentText(QStringLiteral("usd"));
    period->setCurrentIndex(1);
    date->setDate(QDate(2026, 3, 11));
    amount->setText(QStringLiteral("12,345"));
    QVERIFY(clickButton(add, QStringLiteral("Сохранить")));
    QVERIFY(add.isVisible());
    auto *formError = add.findChild<QLabel *>(QStringLiteral("error"));
    QVERIFY(formError && formError->isVisible() && formError->text().contains(QStringLiteral("Введите стоимость")));
    const auto before = subtrack::loadSubscriptions(database, userId, error);
    QVERIFY2(before.has_value(), qPrintable(error));
    QVERIFY(before->isEmpty());

    amount->setText(QStringLiteral("199.90"));
    QVERIFY(clickButton(add, QStringLiteral("Сохранить")));
    QCOMPARE(add.result(), int(QDialog::Accepted));
    const auto saved = subtrack::loadSubscriptions(database, userId, error);
    QVERIFY2(saved.has_value(), qPrintable(error));
    QCOMPARE(saved->size(), 1);
    const auto &original = saved->first();
    QCOMPARE(original.name, QStringLiteral("Видео"));
    QCOMPARE(original.category, QStringLiteral("Медиа"));
    QCOMPARE(original.priceMinor, qint64{19990});
    QCOMPARE(original.currency, QStringLiteral("USD"));
    QCOMPARE(original.period, BillingPeriod::Yearly);
    QCOMPARE(original.nextPayment, QDate(2026, 3, 11));
    QCOMPARE(original.active, true);

    SubscriptionDialog edit(database, userId, &original, nullptr);
    edit.show();
    auto *editName = edit.findChild<QLineEdit *>(QStringLiteral("subscriptionName"));
    auto *editAmount = edit.findChild<QLineEdit *>(QStringLiteral("subscriptionAmount"));
    auto *editActive = edit.findChild<QCheckBox *>(QStringLiteral("subscriptionActive"));
    QVERIFY(editName && editAmount && editActive);
    QCOMPARE(editName->text(), QStringLiteral("Видео"));
    QCOMPARE(editAmount->text(), QStringLiteral("199,90"));
    QVERIFY(editActive->isChecked());
    editName->setText(QStringLiteral("Хранилище"));
    editAmount->setText(QStringLiteral("42,50"));
    editActive->setChecked(false);
    QVERIFY(clickButton(edit, QStringLiteral("Сохранить")));
    QCOMPARE(edit.result(), int(QDialog::Accepted));

    const auto updated = subtrack::loadSubscriptions(database, userId, error);
    QVERIFY2(updated.has_value(), qPrintable(error));
    QCOMPARE(updated->size(), 1);
    QCOMPARE(updated->first().id, original.id);
    QCOMPARE(updated->first().name, QStringLiteral("Хранилище"));
    QCOMPARE(updated->first().priceMinor, qint64{4250});
    QCOMPARE(updated->first().active, false);
}

// UI-03. Отмена сохраняет строку, подтверждение удаляет её.
void UiTest::deletionConfirmation()
{
    const auto &database = fixture->connection();
    QString error;
    const auto userId = subtrack::registerUser(database, login, password, error);
    QVERIFY2(userId > 0, qPrintable(error));
    const auto item = subscription(0, QStringLiteral("Видео"), 3000, QDate::currentDate());
    QVERIFY2(subtrack::addSubscription(database, userId, item, error), qPrintable(error));
    MainWindow window(database);
    window.show();
    QVERIFY(signIn(window));

    auto *table = window.findChild<QTableWidget *>(QStringLiteral("subscriptionsTable"));
    QVERIFY(table && table->isVisible());
    QCOMPARE(table->rowCount(), 1);
    QVERIFY(chooseDeletion(window, QStringLiteral("Отмена")));
    QCOMPARE(table->rowCount(), 1);
    const auto before = subtrack::loadSubscriptions(database, userId, error);
    QVERIFY2(before.has_value(), qPrintable(error));
    QCOMPARE(before->size(), 1);

    QVERIFY(chooseDeletion(window, QStringLiteral("Удалить")));
    QCOMPARE(table->rowCount(), 0);
    const auto after = subtrack::loadSubscriptions(database, userId, error);
    QVERIFY2(after.has_value(), qPrintable(error));
    QVERIFY(after->isEmpty());
}

// UI-04. Проверяем доли категорий, галочки сценария и переключение валюты.
void UiTest::calculatorScenarioAndCurrency()
{
    const auto date = QDate::currentDate();
    auto music = subscription(1, QStringLiteral("Музыка"), 3000, date);
    auto cloud = subscription(2, QStringLiteral("Хранилище"), 12000, date);
    cloud.period = BillingPeriod::Yearly;
    auto foreign = subscription(3, QStringLiteral("Видео"), 500, date);
    foreign.currency = QStringLiteral("USD");
    subtrack::ui::ExpensesPage page(nullptr);
    page.resize(1100, 700);
    page.show();
    page.setSubscriptions({music, cloud, foreign});

    auto *choices = page.findChild<QTableWidget *>(QStringLiteral("expenseChoices"));
    auto *currency = page.findChild<QComboBox *>();
    auto *monthly = page.findChild<QLabel *>(QStringLiteral("currentMonthly"));
    auto *annual = page.findChild<QLabel *>(QStringLiteral("currentAnnual"));
    auto *scenarioMonth = page.findChild<QLabel *>(QStringLiteral("scenarioMonthly"));
    auto *scenarioYear = page.findChild<QLabel *>(QStringLiteral("scenarioAnnual"));
    auto *savings = page.findChild<QLabel *>(QStringLiteral("savings"));
    QVERIFY(choices && currency && monthly && annual && scenarioMonth && scenarioYear && savings);
    QCOMPARE(currency->currentText(), QStringLiteral("RUB"));
    QCOMPARE(choices->rowCount(), 2);
    QVERIFY(choices->item(0, 0) && choices->item(1, 0) && choices->item(1, 2));
    QCOMPARE(choices->item(0, 0)->checkState(), Qt::Checked);
    QCOMPARE(choices->item(1, 0)->checkState(), Qt::Checked);
    QCOMPARE(monthly->text(), QStringLiteral("40,00 ₽"));
    QCOMPARE(annual->text(), QStringLiteral("480,00 ₽"));
    QCOMPARE(scenarioMonth->text(), monthly->text());
    QCOMPARE(scenarioYear->text(), annual->text());
    QList<int> percentages;
    for (const auto *bar : page.findChildren<QProgressBar *>())
        percentages.append(bar->value());
    std::sort(percentages.begin(), percentages.end());
    const QList<int> expected{250, 750};
    QCOMPARE(percentages, expected);

    choices->setCurrentCell(1, 0);
    QTest::keyClick(choices, Qt::Key_Space);
    QCOMPARE(choices->item(1, 0)->checkState(), Qt::Unchecked);
    QCOMPARE(choices->item(1, 2)->text(), QStringLiteral("Отключена"));
    QCOMPARE(scenarioMonth->text(), QStringLiteral("30,00 ₽"));
    QCOMPARE(scenarioYear->text(), QStringLiteral("360,00 ₽"));
    QCOMPARE(savings->text(), QStringLiteral("Экономия: 10,00 ₽ в месяц · 120,00 ₽ в год"));
    choices->setCurrentCell(0, 0);
    QTest::keyClick(choices, Qt::Key_Space);
    QCOMPARE(scenarioMonth->text(), QStringLiteral("0,00 ₽"));
    QCOMPARE(scenarioYear->text(), QStringLiteral("0,00 ₽"));
    QCOMPARE(annual->text(), QStringLiteral("480,00 ₽"));

    currency->setCurrentText(QStringLiteral("USD"));
    QCOMPARE(choices->rowCount(), 1);
    QCOMPARE(monthly->text(), QStringLiteral("5,00 USD"));
    QCOMPARE(annual->text(), QStringLiteral("60,00 USD"));
    currency->setCurrentText(QStringLiteral("RUB"));
    QCOMPARE(choices->rowCount(), 2);
    QCOMPARE(scenarioYear->text(), QStringLiteral("0,00 ₽"));
}

// UI-05. Счётчик и кнопка реагируют на состояние напоминания.
void UiTest::notificationReadAction()
{
    const auto &database = fixture->connection();
    QString error;
    const auto userId = subtrack::registerUser(database, login, password, error);
    QVERIFY2(userId > 0, qPrintable(error));
    const auto item = subscription(0, QStringLiteral("Видео"), 3000, QDate::currentDate().addDays(2));
    QVERIFY2(subtrack::addSubscription(database, userId, item, error), qPrintable(error));
    MainWindow window(database);
    window.show();
    QVERIFY(signIn(window));
    QVERIFY(clickButton(window, QStringLiteral("Уведомления (1)")));

    auto *table = window.findChild<QTableWidget *>(QStringLiteral("remindersTable"));
    auto *markRead = visibleButton(window, QStringLiteral("Отметить прочитанным"));
    QVERIFY(table && table->isVisible() && markRead);
    QCOMPARE(table->rowCount(), 1);
    QVERIFY(table->item(0, 3));
    QCOMPARE(table->item(0, 3)->text(), QStringLiteral("Новое"));
    QVERIFY(!markRead->isEnabled());
    table->selectRow(0);
    QVERIFY(markRead->isEnabled());
    markRead->click();
    QCOMPARE(table->rowCount(), 1);
    QVERIFY(table->item(0, 3));
    QCOMPARE(table->item(0, 3)->text(), QStringLiteral("Прочитано"));
    QVERIFY(visibleButton(window, QStringLiteral("Уведомления")));
    QVERIFY(!markRead->isEnabled());

    const auto saved = subtrack::loadReminders(database, userId, QDate::currentDate(), error);
    QVERIFY2(saved.has_value(), qPrintable(error));
    QCOMPARE(saved->size(), 1);
    QVERIFY(saved->first().read);
}

// UI-06. Проверяем раскрытые списки при исходной тёмной палитре.
void UiTest::readableDropDowns()
{
    QPalette dark = qApp->palette();
    dark.setColor(QPalette::Base, QColor(QStringLiteral("#181818")));
    dark.setColor(QPalette::Text, Qt::white);
    qApp->setPalette(dark);
    subtrack::ui::applyStyle(*qApp);

    SubscriptionDialog dialog(fixture->connection(), 1, nullptr, nullptr);
    dialog.show();
    const auto boxes = dialog.findChildren<QComboBox *>();
    QCOMPARE(boxes.size(), 3);
    for (auto *box : boxes) {
        box->showPopup();
        QCoreApplication::processEvents();
        const auto *view = box->view();
        QVERIFY(view->isVisible());
        const auto palette = view->viewport()->palette();
        QCOMPARE(palette.color(QPalette::Base), QColor(Qt::white));
        QCOMPARE(palette.color(QPalette::Text), QColor(QStringLiteral("#1E293B")));
        QCOMPARE(palette.color(QPalette::Highlight), QColor(QStringLiteral("#2563EB")));
        QCOMPARE(palette.color(QPalette::HighlightedText), QColor(Qt::white));
        box->hidePopup();
    }
}

QTEST_MAIN(UiTest)
#include "tst_ui.moc"
