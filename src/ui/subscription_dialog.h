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

// Общая форма добавления и редактирования подписки.
class SubscriptionDialog final : public QDialog {
public:
    // Заполняет форму данными existing, если передана существующая подписка.
    SubscriptionDialog(const QSqlDatabase &database, qint64 userId,
        const Subscription *existing, QWidget *parent);

private:
    // Проверяет ввод, записывает подписку и закрывает диалог при успехе.
    void save();

    // Соединение, владелец и необязательный ID редактируемой строки.
    QSqlDatabase database;
    qint64 userId;
    std::optional<qint64> subscriptionId;

    // Поля формы и сообщение об ошибке сохранения.
    QLineEdit *name;
    QLineEdit *amount;
    QComboBox *category;
    QComboBox *currency;
    QComboBox *period;
    QDateEdit *date;
    QCheckBox *active;
    QLabel *errorLabel;
};

} // namespace subtrack::ui
