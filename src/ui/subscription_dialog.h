#pragma once

#include "../subscriptions.h"

#include <QDialog>
#include <QSqlDatabase>

class QCheckBox;
class QComboBox;
class QDateEdit;
class QLabel;
class QLineEdit;

namespace subtrack::ui {

class SubscriptionDialog final : public QDialog {
public:
    SubscriptionDialog(const QSqlDatabase &database, qint64 userId,
        const Subscription *existing, QWidget *parent);

private:
    void save();

    QSqlDatabase database;
    qint64 userId;
    std::optional<qint64> subscriptionId;
    QLineEdit *name;
    QLineEdit *amount;
    QComboBox *category;
    QComboBox *currency;
    QComboBox *period;
    QDateEdit *date;
    QCheckBox *active;
    QLabel *errorLabel;
};

} // пространство имён subtrack::ui
