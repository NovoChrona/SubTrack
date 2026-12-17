#pragma once

#include "../subscriptions.h"

#include <QMainWindow>
#include <QSqlDatabase>

class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;
class QTableWidget;
class QTimer;

namespace subtrack::ui {

class ExpensesPage;

// Главное окно управляет сеансом пользователя и обновлением разделов после операций с базой.
class MainWindow final : public QMainWindow {
public:
    // Собирает страницы и таймер, используя уже настроенное соединение.
    explicit MainWindow(const QSqlDatabase &database);

private:
    // Создаёт общую страницу входа и регистрации.
    QWidget *createAuthPage();
    // Создаёт рабочую область с боковым меню и тремя разделами.
    QWidget *createWorkspace();
    // Создаёт таблицу подписок и карточку ближайшего платежа.
    QWidget *createSubscriptionsPage();
    // Создаёт таблицы напоминаний и предстоящих платежей.
    QWidget *createNotificationsPage();

    // Переключает поля и подписи между входом и регистрацией.
    void setRegistrationMode(bool registerAccount);
    // Проверяет поля и открывает рабочую область при успешном входе или регистрации.
    void authenticate();
    // Завершает текущий сеанс и возвращает экран входа.
    void signOut();
    // Переносит просроченные платежи и обновляет данные во всех разделах.
    bool refreshSubscriptions();
    // Открывает добавление или редактирование в зависимости от existing.
    void openSubscription(const Subscription *existing);
    // Запрашивает подтверждение перед удалением подписки.
    void confirmDeletion(const Subscription &subscription);
    // Обновляет ближайший платёж, список напоминаний и счётчик непрочитанных.
    void refreshNotifications();
    // Возвращает ID выбранного непрочитанного напоминания или 0.
    qint64 selectedUnreadReminder() const;
    // Сохраняет статус прочтения и обновляет раздел.
    void readSelectedReminder();

    // Соединение с SQLite и состояние текущего сеанса.
    QSqlDatabase database;
    qint64 userId = 0;
    bool registering = false;
    QList<Subscription> subscriptions;
    QDate lastSubscriptionRefreshDate;

    // Верхний уровень навигации и элементы страницы входа.
    QStackedWidget *root;
    QWidget *authPage;
    QWidget *workspace;
    QLabel *authTitle;
    QLabel *authHint;
    QLabel *authError;
    QLineEdit *loginInput;
    QLineEdit *passwordInput;
    QLabel *confirmationLabel;
    QLineEdit *confirmationInput;
    QPushButton *authAction;
    QPushButton *authSwitch;

    // Рабочие разделы, пункты меню и элементы списка подписок.
    QStackedWidget *sections;
    QLabel *accountName;
    QPushButton *subscriptionsNav;
    QPushButton *notificationsNav;
    QLabel *nextPayment;
    QLabel *subscriptionsEmpty;
    QTableWidget *subscriptionsTable;
    ExpensesPage *expensesPage;

    // Элементы раздела уведомлений и таймер его обновления.
    QTableWidget *remindersTable;
    QTableWidget *upcomingTable;
    QLabel *remindersStatus;
    QLabel *upcomingStatus;
    QPushButton *markRead;
    QTimer *reminderTimer;
};

} // namespace subtrack::ui
