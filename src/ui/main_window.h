#pragma once

#include "../subscriptions.h"

#include <QMainWindow>
#include <QSqlDatabase>

class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;
class QTableWidget;

namespace subtrack::ui {

class ExpensesPage;

class MainWindow final : public QMainWindow {
public:
    explicit MainWindow(const QSqlDatabase &database);

private:
    QWidget *createAuthPage();
    QWidget *createWorkspace();
    QWidget *createSubscriptionsPage();

    void setRegistrationMode(bool registerAccount);
    void authenticate();
    void signOut();
    bool refreshSubscriptions();
    void openSubscription(const Subscription *existing);
    void confirmDeletion(const Subscription &subscription);

    QSqlDatabase database;
    qint64 userId = 0;
    bool registering = false;
    QList<Subscription> subscriptions;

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

    QStackedWidget *sections;
    QLabel *accountName;
    QPushButton *subscriptionsNav;
    QLabel *nextPayment;
    QLabel *subscriptionsEmpty;
    QTableWidget *subscriptionsTable;
    ExpensesPage *expensesPage;
};

} // пространство имён subtrack::ui
