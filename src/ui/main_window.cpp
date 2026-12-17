#include "main_window.h"
#include "expenses_page.h"
#include "subscription_dialog.h"
#include "widgets.h"
#include "../auth.h"
#include "../notifications.h"

#include <QApplication>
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
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

namespace {

// Заполняет существующую строку таблицы текстом по столбцам.
void setRow(QTableWidget *table, int row, const QStringList &values)
{
    for (int i = 0; i < values.size(); ++i)
        table->setItem(row, i, new QTableWidgetItem(values[i]));
}

} // namespace

// Настраивает главное окно, страницы и периодическое обновление напоминаний.
subtrack::ui::MainWindow::MainWindow(const QSqlDatabase &database)
    : database(database)
{
    setWindowTitle(QStringLiteral("SubTrack"));
    resize(1280, 800);
    setMinimumSize(1000, 650);

    // На верхнем уровне переключаемся между входом и рабочей областью.
    root = new QStackedWidget(this);
    setCentralWidget(root);
    authPage = createAuthPage();
    workspace = createWorkspace();
    root->addWidget(authPage);
    root->addWidget(workspace);
    statusBar()->setSizeGripEnabled(false);
    statusBar()->hide();

    // Таймер настроен на минуту. Его запускает успешный вход.
    reminderTimer = new QTimer(this);
    reminderTimer->setInterval(60000);
    connect(reminderTimer, &QTimer::timeout, this, [this] {
        // При смене дня загружаем новые даты перед обновлением напоминаний.
        // Открытый диалог работает с записью из текущего списка.
        if (lastSubscriptionRefreshDate != QDate::currentDate() && !QApplication::activeModalWidget())
            refreshSubscriptions();
        else
            refreshNotifications();
    });
    setRegistrationMode(false);
}

// Собирает форму входа и регистрации с общими полями и обработчиками.
QWidget *subtrack::ui::MainWindow::createAuthPage()
{
    // Центрируем карточку формы с помощью свободного места в раскладке.
    auto *page = new QWidget(root);
    auto *pageLayout = new QVBoxLayout(page);
    auto *form = card(page);
    form->setFixedWidth(470);
    pageLayout->addStretch();
    pageLayout->addWidget(form, 0, Qt::AlignHCenter);
    pageLayout->addStretch();

    // Заголовок и подсказка будут меняться при переключении режима.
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

    // Поля пароля маскируют ввод. Подтверждение используется при регистрации.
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

    // Сообщение об ошибке и кнопки находятся под полями.
    authError = label({}, form, QStringLiteral("error"));
    authError->setWordWrap(true);
    layout->addWidget(authError);
    layout->addSpacing(6);
    authAction = button({}, form, QStringLiteral("primary"));
    authSwitch = button({}, form, QStringLiteral("link"));
    layout->addWidget(authAction);
    layout->addWidget(authSwitch);

    // Enter переводит фокус к следующему полю или отправляет готовую форму.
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

// Создаёт боковое меню и страницы, доступные после входа.
QWidget *subtrack::ui::MainWindow::createWorkspace()
{
    auto *page = new QWidget(root);
    auto *layout = new QHBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    // В боковой панели постоянно видны название приложения и навигация.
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

    // Группа кнопок оставляет отмеченным только текущий раздел.
    subscriptionsNav = button(QStringLiteral("Подписки"), sidebar, QStringLiteral("nav"));
    auto *expensesNav = button(QStringLiteral("Калькулятор расходов"), sidebar, QStringLiteral("nav"));
    notificationsNav = button(QStringLiteral("Уведомления"), sidebar, QStringLiteral("nav"));
    auto *group = new QButtonGroup(sidebar);
    for (auto *nav : {subscriptionsNav, expensesNav, notificationsNav}) {
        nav->setCheckable(true);
        group->addButton(nav);
        menu->addWidget(nav);
    }
    subscriptionsNav->setChecked(true);
    menu->addStretch();

    // В нижней части меню находятся логин текущего пользователя и выход.
    menu->addWidget(label(QStringLiteral("Пользователь"), sidebar, QStringLiteral("muted")));
    accountName = label({}, sidebar);
    accountName->setWordWrap(true);
    menu->addWidget(accountName);
    auto *logout = button(QStringLiteral("Выйти"), sidebar);
    menu->addWidget(logout);
    layout->addWidget(sidebar);

    // Внутренний стек страниц переключается независимо от экрана входа.
    sections = new QStackedWidget(page);
    auto *subscriptionsPage = createSubscriptionsPage();
    expensesPage = new ExpensesPage(sections);
    auto *notificationsPage = createNotificationsPage();
    sections->addWidget(subscriptionsPage);
    sections->addWidget(expensesPage);
    sections->addWidget(notificationsPage);
    layout->addWidget(sections, 1);

    // При открытии раздела перечитываем подписки для таблиц и расчётов.
    connect(subscriptionsNav, &QPushButton::clicked, this, [this, subscriptionsPage] {
        sections->setCurrentWidget(subscriptionsPage);
        refreshSubscriptions();
    });
    connect(expensesNav, &QPushButton::clicked, this, [this] {
        sections->setCurrentWidget(expensesPage);
        refreshSubscriptions();
    });
    connect(notificationsNav, &QPushButton::clicked, this, [this, notificationsPage] {
        sections->setCurrentWidget(notificationsPage);
        refreshSubscriptions();
    });
    connect(logout, &QPushButton::clicked, this, &MainWindow::signOut);
    return page;
}

// Собирает список подписок, кнопку добавления и карточку ближайшего платежа.
QWidget *subtrack::ui::MainWindow::createSubscriptionsPage()
{
    auto *page = new QWidget(sections);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(32, 32, 32, 28);
    layout->setSpacing(15);
    // Добавление открывает форму без существующей записи.
    auto *header = new QHBoxLayout;
    header->addWidget(label(QStringLiteral("Подписки"), page, QStringLiteral("heading")));
    header->addStretch();
    auto *add = button(QStringLiteral("+ Добавить подписку"), page, QStringLiteral("primary"));
    header->addWidget(add);
    layout->addLayout(header);
    connect(add, &QPushButton::clicked, this, [this] { openSubscription(nullptr); });

    // Карточка заполняется при обновлении уведомлений.
    auto *paymentCard = card(page);
    auto *paymentLayout = new QVBoxLayout(paymentCard);
    paymentLayout->setContentsMargins(18, 12, 18, 12);
    paymentLayout->addWidget(label(QStringLiteral("Ближайший платёж"), paymentCard, QStringLiteral("muted")));
    nextPayment = label({}, paymentCard, QStringLiteral("section"));
    nextPayment->setWordWrap(true);
    paymentLayout->addWidget(nextPayment);
    layout->addWidget(paymentCard);

    // Таблица содержит постоянный статус подписки и отдельный столбец для действий.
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

// Создаёт раздел уведомлений с таблицами напоминаний и предстоящих платежей.
QWidget *subtrack::ui::MainWindow::createNotificationsPage()
{
    auto *page = new QWidget(sections);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(32, 32, 32, 28);
    layout->setSpacing(15);
    layout->addWidget(label(QStringLiteral("Уведомления"), page, QStringLiteral("heading")));
    auto *hint = label(QStringLiteral("Напоминания появляются за три дня до следующего платежа."),
        page, QStringLiteral("muted"));
    hint->setWordWrap(true);
    layout->addWidget(hint);

    // Первая карточка показывает напоминания и позволяет менять их статус.
    auto *reminders = card(page);
    auto *remindersLayout = new QVBoxLayout(reminders);
    remindersLayout->setContentsMargins(14, 12, 14, 12);
    auto *remindersHeader = new QHBoxLayout;
    remindersHeader->addWidget(label(QStringLiteral("Напоминания"), reminders, QStringLiteral("section")));
    remindersHeader->addStretch();
    markRead = button(QStringLiteral("Отметить прочитанным"), reminders);
    markRead->setEnabled(false);
    remindersHeader->addWidget(markRead);
    remindersLayout->addLayout(remindersHeader);
    remindersStatus = label({}, reminders, QStringLiteral("muted"));
    remindersStatus->setWordWrap(true);
    remindersLayout->addWidget(remindersStatus);
    remindersTable = table({QStringLiteral("Подписка"), QStringLiteral("Дата платежа"),
        QStringLiteral("Стоимость"), QStringLiteral("Статус")}, reminders);
    remindersTable->setObjectName(QStringLiteral("remindersTable"));
    remindersLayout->addWidget(remindersTable);
    layout->addWidget(reminders, 1);

    // Во второй карточке показываются предстоящие платежи активных подписок.
    auto *upcoming = card(page);
    auto *upcomingLayout = new QVBoxLayout(upcoming);
    upcomingLayout->setContentsMargins(14, 12, 14, 12);
    upcomingLayout->addWidget(label(QStringLiteral("Предстоящие платежи"), upcoming, QStringLiteral("section")));
    upcomingStatus = label(QStringLiteral("Предстоящих платежей пока нет."), upcoming, QStringLiteral("muted"));
    upcomingLayout->addWidget(upcomingStatus);
    upcomingTable = table({QStringLiteral("Подписка"), QStringLiteral("Дата платежа"),
        QStringLiteral("Стоимость")}, upcoming);
    upcomingLayout->addWidget(upcomingTable);
    layout->addWidget(upcoming, 1);

    // Действие доступно только для выбранного непрочитанного напоминания.
    connect(remindersTable, &QTableWidget::itemSelectionChanged, this, [this] {
        markRead->setEnabled(selectedUnreadReminder() != 0);
    });
    connect(markRead, &QPushButton::clicked, this, &MainWindow::readSelectedReminder);
    return page;
}

// Меняет содержание общей формы при переходе между входом и регистрацией.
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
    // Сбрасываем пароль и ошибки предыдущего режима, оставляя введённый логин.
    confirmationLabel->setVisible(registering);
    confirmationInput->setVisible(registering);
    confirmationInput->clear();
    passwordInput->clear();
    authError->hide();
    loginInput->setFocus();
}

// Проверяет форму и переводит приложение в рабочий режим после успешной авторизации.
void subtrack::ui::MainWindow::authenticate()
{
    // Проверки на экране выполняются до вызова функций аккаунта.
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
    // Нулевой ID означает, что сеанс не начался. Оставляем форму открытой.
    if (userId == 0) {
        authError->setText(error);
        authError->show();
        return;
    }

    // Успешный вход открывает список подписок и запускает проверку напоминаний.
    accountName->setText(login);
    passwordInput->clear();
    confirmationInput->clear();
    sections->setCurrentIndex(0);
    subscriptionsNav->setChecked(true);
    root->setCurrentWidget(workspace);
    statusBar()->show();
    refreshSubscriptions();
    reminderTimer->start();
    if (registering)
        statusBar()->showMessage(QStringLiteral("Аккаунт создан."), 4000);
}

// Завершает сеанс, убирает пользовательские данные с экрана и возвращает форму входа.
void subtrack::ui::MainWindow::signOut()
{
    // Останавливаем обновления и очищаем данные, загруженные для аккаунта.
    reminderTimer->stop();
    userId = 0;
    subscriptions.clear();
    accountName->clear();
    expensesPage->setSubscriptions({});
    subscriptionsTable->setRowCount(0);
    remindersTable->setRowCount(0);
    upcomingTable->setRowCount(0);
    // Вход открывается с очищенными полями пароля и без сообщений рабочей области.
    statusBar()->clearMessage();
    statusBar()->hide();
    root->setCurrentWidget(authPage);
    setRegistrationMode(false);
}

// Загружает подписки пользователя и передаёт свежие данные всем зависимым разделам.
bool subtrack::ui::MainWindow::refreshSubscriptions()
{
    QString error;
    const QDate today = QDate::currentDate();
    lastSubscriptionRefreshDate = {};
    if (!advanceOverduePayments(database, userId, today, error)) {
        statusBar()->showMessage(QStringLiteral("Не удалось обновить даты платежей. %1").arg(error), 8000);
        return false;
    }

    const auto items = loadSubscriptions(database, userId, error);
    if (!items) {
        statusBar()->showMessage(QStringLiteral("Не удалось загрузить подписки. %1").arg(error), 8000);
        return false;
    }
    // Перестраиваем таблицу по результату успешного запроса.
    subscriptions = *items;
    lastSubscriptionRefreshDate = today;
    subscriptionsTable->setRowCount(0);
    for (const Subscription &subscription : subscriptions) {
        const int row = subscriptionsTable->rowCount();
        subscriptionsTable->insertRow(row);
        setRow(subscriptionsTable, row, {subscription.name, subscription.category,
            moneyText(subscription.priceMinor, subscription.currency),
            subscription.period == BillingPeriod::Monthly ? QStringLiteral("Ежемесячно") : QStringLiteral("Ежегодно"),
            dateText(subscription.nextPayment), subscription.active ? QStringLiteral("Активна") : QStringLiteral("Отключена")});

        // Обработчики захватывают копию подписки, поэтому им не нужен номер строки.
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
    // Один список используется в таблице подписок, калькуляторе и уведомлениях.
    subscriptionsEmpty->setVisible(subscriptions.isEmpty());
    expensesPage->setSubscriptions(subscriptions);
    refreshNotifications();
    return true;
}

// Показывает модальный диалог и обновляет данные после подтверждённого сохранения.
void subtrack::ui::MainWindow::openSubscription(const Subscription *existing)
{
    SubscriptionDialog editor(database, userId, existing, this);
    if (editor.exec() == QDialog::Accepted && refreshSubscriptions())
        statusBar()->showMessage(QStringLiteral("Подписка сохранена."), 4000);
}

// Просит подтверждение удаления, затем удаляет выбранную подписку текущего пользователя.
void subtrack::ui::MainWindow::confirmDeletion(const Subscription &subscription)
{
    // Отмена выбрана по умолчанию и срабатывает по Escape.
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

    // Связанные напоминания удалит SQLite. После успешной записи перечитываем список.
    QString error;
    if (!deleteSubscription(database, userId, subscription.id, error)) {
        QMessageBox::warning(this, QStringLiteral("Не удалось удалить подписку"), error);
        return;
    }
    if (refreshSubscriptions())
        statusBar()->showMessage(QStringLiteral("Подписка удалена."), 4000);
}

// Синхронизирует карточку ближайшей оплаты, таблицы и счётчик уведомлений.
void subtrack::ui::MainWindow::refreshNotifications()
{
    if (userId == 0)
        return;

    // В отсортированном списке первая активная подписка с непрошедшей датой является ближайшей.
    const QDate today = QDate::currentDate();
    const auto next = std::find_if(subscriptions.cbegin(), subscriptions.cend(), [today](const Subscription &subscription) {
        return subscription.active && subscription.nextPayment >= today;
    });
    nextPayment->setText(next == subscriptions.cend() ? QStringLiteral("Нет предстоящих платежей")
        : QStringLiteral("%1 · %2 · %3").arg(next->name, moneyText(next->priceMinor, next->currency), dateText(next->nextPayment)));
    // Запоминаем выбранное напоминание, чтобы восстановить выделение после обновления.
    const qint64 previousSelection = selectedUnreadReminder();
    QString error;
    const auto reminders = loadReminders(database, userId, today, error);
    remindersTable->setRowCount(0);
    markRead->setEnabled(false);
    int unread = 0;
    if (reminders) {
        remindersStatus->setText(QStringLiteral("Новых напоминаний пока нет."));
        remindersStatus->setVisible(reminders->isEmpty());
        for (const PaymentReminder &item : *reminders) {
            const int row = remindersTable->rowCount();
            remindersTable->insertRow(row);
            setRow(remindersTable, row, {item.subscriptionName, dateText(item.paymentDate),
                moneyText(item.priceMinor, item.currency), item.read ? QStringLiteral("Прочитано") : QStringLiteral("Новое")});
            // Скрытые данные ячейки хранят ID и признак прочтения для обработчика кнопки.
            auto *first = remindersTable->item(row, 0);
            first->setData(Qt::UserRole, item.id);
            first->setData(Qt::UserRole + 1, item.read);
            if (!item.read)
                ++unread;
            if (item.id == previousSelection && !item.read)
                remindersTable->selectRow(row);
        }
    } else {
        remindersStatus->setText(QStringLiteral("Не удалось загрузить напоминания. %1").arg(error));
        remindersStatus->show();
    }
    // Счётчик в меню позволяет увидеть новые напоминания из другого раздела.
    notificationsNav->setText(unread > 0
        ? QStringLiteral("Уведомления (%1)").arg(unread) : QStringLiteral("Уведомления"));

    // Список предстоящих платежей включает и сегодня, и более поздние даты.
    upcomingTable->setRowCount(0);
    for (const Subscription &item : subscriptions) {
        if (!item.active || item.nextPayment < today)
            continue;
        const int row = upcomingTable->rowCount();
        upcomingTable->insertRow(row);
        setRow(upcomingTable, row, {item.name, dateText(item.nextPayment), moneyText(item.priceMinor, item.currency)});
    }
    upcomingStatus->setVisible(upcomingTable->rowCount() == 0);
}

// Возвращает ID только при выборе непрочитанной строки в таблице.
qint64 subtrack::ui::MainWindow::selectedUnreadReminder() const
{
    const auto *item = remindersTable->item(remindersTable->currentRow(), 0);
    return item && item->isSelected() && !item->data(Qt::UserRole + 1).toBool()
        ? item->data(Qt::UserRole).toLongLong() : 0;
}

// Записывает факт прочтения в SQLite и обновляет интерфейс.
void subtrack::ui::MainWindow::readSelectedReminder()
{
    const qint64 reminder = selectedUnreadReminder();
    if (reminder == 0)
        return;
    // Проверка владельца уведомления выполняется при записи в базе.
    QString error;
    if (!markReminderRead(database, userId, reminder, error)) {
        statusBar()->showMessage(error, 8000);
        return;
    }
    refreshNotifications();
}
