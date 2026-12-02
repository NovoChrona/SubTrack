#pragma once

#include "../expenses.h"

#include <QWidget>

class QComboBox;
class QLabel;
class QTableWidget;
class QVBoxLayout;

namespace subtrack::ui {

class ExpensesPage final : public QWidget {
public:
    explicit ExpensesPage(QWidget *parent);
    void setSubscriptions(const QList<Subscription> &items);

private:
    void showCurrency();
    void refreshCalculation();
    void showCategories(const QMap<QString, qint64> &categories, const QString &currency);

    QList<Subscription> subscriptions;
    QSet<qint64> excluded;
    QComboBox *currencyBox;
    QTableWidget *choices;
    QVBoxLayout *chartRows;
    QLabel *monthlyAmount;
    QLabel *annualAmount;
    QLabel *currentMonthly;
    QLabel *currentAnnual;
    QLabel *scenarioMonthly;
    QLabel *scenarioAnnual;
    QLabel *savings;
    QLabel *calculationError;
};

} // пространство имён subtrack::ui
