#include "main_window.h"
#include "expenses_page.h"
#include "subscription_dialog.h"
#include "widgets.h"
#include "../auth.h"

#include <QButtonGroup>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace {

void setRow(QTableWidget *table, int row, const QStringList &values)
{
    for (int i = 0; i < values.size(); ++i)
        table->setItem(row, i, new QTableWidgetItem(values[i]));
}

} // анонимное пространство имён

subtrack::ui::MainWindow::MainWindow(const QSqlDatabase &database)
    : database(database)
{
    setWindowTitle(QStringLiteral("SubTrack"));
    resize(1280, 800);
    setMinimumSize(1000, 650);

    root = new QStackedWidget(this);
    setCentralWidget(root);
    authPage = createAuthPage();
    workspace = createWorkspace();
    root->addWidget(authPage);
    root->addWidget(workspace);
    statusBar()->setSizeGripEnabled(false);
    statusBar()->hide();

    setRegistrationMode(false);
}

QWidget *subtrack::ui::MainWindow::createAuthPage()
{
    auto *page = new QWidget(root);
    auto *pageLayout = new QVBoxLayout(page);
    auto *form = card(page);
    form->setFixedWidth(470);
    pageLayout->addStretch();
    pageLayout->addWidget(form, 0, Qt::AlignHCenter);
    pageLayout->addStretch();

    auto *layout = new QVBoxLayout(form);
    layout->setContentsMargins(36, 33, 36, 31);
    layout->setSpacing(9);
    layout->addWidget(label(QStringLiteral("SubTrack"), form, QStringLiteral("brand")));
    layout->addSpacing(14);
    authTitle = label({}, form, QStringLiteral("heading"));
    layout->addWidget(authTitle);
    authHint = label({}, form, QStringLiteral("muted"));
    authHint->setWordWrap(true);
    layout->addWidget(authHint);
    layout->addSpacing(14);

    loginInput = new QLineEdit(form);
    loginInput->setObjectName(QStringLiteral("loginInput"));
    loginInput->setPlaceholderText(QStringLiteral("Введите логин"));
    auto *loginLabel = label(QStringLiteral("Логин"), form);
    loginLabel->setBuddy(loginInput);
    layout->addWidget(loginLabel);
    layout->addWidget(loginInput);
    passwordInput = new QLineEdit(form);
    passwordInput->setObjectName(QStringLiteral("passwordInput"));
    passwordInput->setEchoMode(QLineEdit::Password);
    auto *passwordLabel = label(QStringLiteral("Пароль"), form);
    passwordLabel->setBuddy(passwordInput);
    layout->addWidget(passwordLabel);
    layout->addWidget(passwordInput);
    confirmationInput = new QLineEdit(form);
    confirmationInput->setObjectName(QStringLiteral("confirmationInput"));
    confirmationInput->setEchoMode(QLineEdit::Password);
    confirmationInput->setPlaceholderText(QStringLiteral("Повторите пароль"));
    confirmationLabel = label(QStringLiteral("Подтверждение пароля"), form);
    confirmationLabel->setBuddy(confirmationInput);
    layout->addWidget(confirmationLabel);
    layout->addWidget(confirmationInput);

    authError = label({}, form, QStringLiteral("error"));
    authError->setWordWrap(true);
    layout->addWidget(authError);
    layout->addSpacing(6);
    authAction = button({}, form, QStringLiteral("primary"));
    authSwitch = button({}, form, QStringLiteral("link"));
    layout->addWidget(authAction);
    layout->addWidget(authSwitch);

    connect(authAction, &QPushButton::clicked, this, &MainWindow::authenticate);
    connect(authSwitch, &QPushButton::clicked, this, [this] { setRegistrationMode(!registering); });
    connect(loginInput, &QLineEdit::returnPressed, passwordInput, qOverload<>(&QLineEdit::setFocus));
    connect(passwordInput, &QLineEdit::returnPressed, this, [this] {
        if (registering)
            confirmationInput->setFocus();
        else
            authenticate();
    });
    connect(confirmationInput, &QLineEdit::returnPressed, this, &MainWindow::authenticate);
    return page;
}

QWidget *subtrack::ui::MainWindow::createWorkspace()
{
    auto *page = new QWidget(root);
    auto *layout = new QHBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto *sidebar = new QFrame(page);
    sidebar->setObjectName(QStringLiteral("sidebar"));
    sidebar->setFixedWidth(236);
    auto *menu = new QVBoxLayout(sidebar);
    menu->setContentsMargins(16, 28, 16, 24);
    menu->setSpacing(8);
    auto *brand = label(QStringLiteral("SubTrack"), sidebar, QStringLiteral("brand"));
    brand->setContentsMargins(10, 0, 0, 0);
    menu->addWidget(brand);
    menu->addSpacing(28);

    subscriptionsNav = button(QStringLiteral("Подписки"), sidebar, QStringLiteral("nav"));
    auto *expensesNav = button(QStringLiteral("Калькулятор расходов"), sidebar, QStringLiteral("nav"));
    auto *group = new QButtonGroup(sidebar);
    for (auto *nav : {subscriptionsNav, expensesNav}) {
        nav->setCheckable(true);
        group->addButton(nav);
        menu->addWidget(nav);
    }
    subscriptionsNav->setChecked(true);
    menu->addStretch();

    menu->addWidget(label(QStringLiteral("Пользователь"), sidebar, QStringLiteral("muted")));
    accountName = label({}, sidebar);
    accountName->setWordWrap(true);
    menu->addWidget(accountName);
    auto *logout = button(QStringLiteral("Выйти"), sidebar);
    menu->addWidget(logout);
    layout->addWidget(sidebar);

    sections = new QStackedWidget(page);
    auto *subscriptionsPage = createSubscriptionsPage();
    expensesPage = new ExpensesPage(sections);
    sections->addWidget(subscriptionsPage);
    sections->addWidget(expensesPage);
    layout->addWidget(sections, 1);

    connect(subscriptionsNav, &QPushButton::clicked, this, [this, subscriptionsPage] {
        sections->setCurrentWidget(subscriptionsPage);
        refreshSubscriptions();
    });
    connect(expensesNav, &QPushButton::clicked, this, [this] {
        sections->setCurrentWidget(expensesPage);
        refreshSubscriptions();
    });
    connect(logout, &QPushButton::clicked, this, &MainWindow::signOut);
    return page;
}

QWidget *subtrack::ui::MainWindow::createSubscriptionsPage()
{
    auto *page = new QWidget(sections);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(32, 32, 32, 28);
    layout->setSpacing(15);
    auto *header = new QHBoxLayout;
    header->addWidget(label(QStringLiteral("Подписки"), page, QStringLiteral("heading")));
    header->addStretch();
    auto *add = button(QStringLiteral("+ Добавить подписку"), page, QStringLiteral("primary"));
    header->addWidget(add);
    layout->addLayout(header);
    connect(add, &QPushButton::clicked, this, [this] { openSubscription(nullptr); });

    auto *paymentCard = card(page);
    auto *paymentLayout = new QVBoxLayout(paymentCard);
    paymentLayout->setContentsMargins(18, 12, 18, 12);
    paymentLayout->addWidget(label(QStringLiteral("Ближайший платёж"), paymentCard, QStringLiteral("muted")));
    nextPayment = label({}, paymentCard, QStringLiteral("section"));
    nextPayment->setWordWrap(true);
    paymentLayout->addWidget(nextPayment);
    layout->addWidget(paymentCard);

    auto *listCard = card(page);
    auto *listLayout = new QVBoxLayout(listCard);
    listLayout->setContentsMargins(14, 12, 14, 12);
    listLayout->addWidget(label(QStringLiteral("Все подписки"), listCard, QStringLiteral("section")));
    subscriptionsEmpty = label(QStringLiteral("Добавьте первую подписку, чтобы отслеживать платежи."),
        listCard, QStringLiteral("muted"));
    subscriptionsEmpty->setWordWrap(true);
    listLayout->addWidget(subscriptionsEmpty);
    subscriptionsTable = table({QStringLiteral("Название"), QStringLiteral("Категория"), QStringLiteral("Стоимость"),
        QStringLiteral("Период"), QStringLiteral("След. платёж"), QStringLiteral("Статус"), QStringLiteral("Действия")}, listCard);
    subscriptionsTable->setObjectName(QStringLiteral("subscriptionsTable"));
    subscriptionsTable->verticalHeader()->setDefaultSectionSize(53);
    subscriptionsTable->horizontalHeader()->setSectionResizeMode(6, QHeaderView::Fixed);
    subscriptionsTable->setColumnWidth(6, 222);
    listLayout->addWidget(subscriptionsTable);
    layout->addWidget(listCard, 1);
    return page;
}

void subtrack::ui::MainWindow::setRegistrationMode(bool registerAccount)
{
    registering = registerAccount;
    authTitle->setText(registering ? QStringLiteral("Создать аккаунт") : QStringLiteral("Вход в SubTrack"));
    authHint->setText(registering ? QStringLiteral("Зарегистрируйтесь, чтобы вести учёт подписок.")
                                  : QStringLiteral("Войдите, чтобы управлять подписками."));
    passwordInput->setPlaceholderText(registering ? QStringLiteral("Придумайте пароль") : QStringLiteral("Введите пароль"));
    authAction->setText(registering ? QStringLiteral("Зарегистрироваться") : QStringLiteral("Войти"));
    authSwitch->setText(registering ? QStringLiteral("Уже есть аккаунт? Войти")
                                    : QStringLiteral("Нет аккаунта? Зарегистрироваться"));
    confirmationLabel->setVisible(registering);
    confirmationInput->setVisible(registering);
    confirmationInput->clear();
    passwordInput->clear();
    authError->hide();
    loginInput->setFocus();
}

void subtrack::ui::MainWindow::authenticate()
{
    const QString login = loginInput->text().trimmed();
    const QString password = passwordInput->text();
    QString error;
    if (login.isEmpty() || password.isEmpty()) {
        error = QStringLiteral("Заполните логин и пароль.");
    } else if (registering && password != confirmationInput->text()) {
        error = QStringLiteral("Пароли должны совпадать.");
        confirmationInput->setFocus();
    } else {
        userId = registering ? registerUser(database, login, password, error)
                             : authenticateUser(database, login, password, error);
    }
    if (userId == 0) {
        authError->setText(error);
        authError->show();
        return;
    }

    accountName->setText(login);
    passwordInput->clear();
    confirmationInput->clear();
    sections->setCurrentIndex(0);
    subscriptionsNav->setChecked(true);
    root->setCurrentWidget(workspace);
    statusBar()->show();
    refreshSubscriptions();
    if (registering)
        statusBar()->showMessage(QStringLiteral("Аккаунт создан."), 4000);
}

void subtrack::ui::MainWindow::signOut()
{
    userId = 0;
    subscriptions.clear();
    accountName->clear();
    expensesPage->setSubscriptions({});
    subscriptionsTable->setRowCount(0);
    statusBar()->clearMessage();
    statusBar()->hide();
    root->setCurrentWidget(authPage);
    setRegistrationMode(false);
}

bool subtrack::ui::MainWindow::refreshSubscriptions()
{
    QString error;
    const auto items = loadSubscriptions(database, userId, error);
    if (!items) {
        statusBar()->showMessage(QStringLiteral("Не удалось загрузить подписки. %1").arg(error), 8000);
        return false;
    }
    subscriptions = *items;
    subscriptionsTable->setRowCount(0);
    for (const Subscription &subscription : subscriptions) {
        const int row = subscriptionsTable->rowCount();
        subscriptionsTable->insertRow(row);
        setRow(subscriptionsTable, row, {subscription.name, subscription.category,
            moneyText(subscription.priceMinor, subscription.currency),
            subscription.period == BillingPeriod::Monthly ? QStringLiteral("Ежемесячно") : QStringLiteral("Ежегодно"),
            dateText(subscription.nextPayment), subscription.active ? QStringLiteral("Активна") : QStringLiteral("Отключена")});

        auto *actions = new QWidget(subscriptionsTable);
        auto *buttons = new QHBoxLayout(actions);
        buttons->setContentsMargins(4, 1, 4, 1);
        buttons->setSpacing(6);
        auto *edit = button(QStringLiteral("Редактировать"), actions, QStringLiteral("edit"));
        auto *remove = button(QStringLiteral("Удалить"), actions, QStringLiteral("danger"));
        buttons->addWidget(edit);
        buttons->addWidget(remove);
        subscriptionsTable->setCellWidget(row, 6, actions);
        connect(edit, &QPushButton::clicked, this, [this, subscription] { openSubscription(&subscription); });
        connect(remove, &QPushButton::clicked, this, [this, subscription] { confirmDeletion(subscription); });
    }
    subscriptionsEmpty->setVisible(subscriptions.isEmpty());
    const QDate today = QDate::currentDate();
    const auto next = std::find_if(subscriptions.cbegin(), subscriptions.cend(), [today](const Subscription &subscription) {
        return subscription.active && subscription.nextPayment >= today;
    });
    nextPayment->setText(next == subscriptions.cend() ? QStringLiteral("Нет предстоящих платежей")
        : QStringLiteral("%1 · %2 · %3").arg(next->name, moneyText(next->priceMinor, next->currency), dateText(next->nextPayment)));
    expensesPage->setSubscriptions(subscriptions);
    return true;
}

void subtrack::ui::MainWindow::openSubscription(const Subscription *existing)
{
    SubscriptionDialog editor(database, userId, existing, this);
    if (editor.exec() == QDialog::Accepted && refreshSubscriptions())
        statusBar()->showMessage(QStringLiteral("Подписка сохранена."), 4000);
}

void subtrack::ui::MainWindow::confirmDeletion(const Subscription &subscription)
{
    QMessageBox confirm(QMessageBox::Question, QStringLiteral("Удаление подписки"),
        QStringLiteral("Удалить подписку «%1» и связанные напоминания?").arg(subscription.name), QMessageBox::NoButton, this);
    confirm.setTextFormat(Qt::PlainText);
    auto *cancel = confirm.addButton(QStringLiteral("Отмена"), QMessageBox::RejectRole);
    auto *remove = button(QStringLiteral("Удалить"), &confirm, QStringLiteral("danger"));
    confirm.addButton(remove, QMessageBox::DestructiveRole);
    confirm.setDefaultButton(cancel);
    confirm.setEscapeButton(cancel);
    confirm.exec();
    if (confirm.clickedButton() != remove)
        return;

    QString error;
    if (!deleteSubscription(database, userId, subscription.id, error)) {
        QMessageBox::warning(this, QStringLiteral("Не удалось удалить подписку"), error);
        return;
    }
    if (refreshSubscriptions())
        statusBar()->showMessage(QStringLiteral("Подписка удалена."), 4000);
}
