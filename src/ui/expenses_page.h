#pragma once

#include "../expenses.h"

#include <QWidget>

class QComboBox;
class QLabel;
class QTableWidget;
class QVBoxLayout;

namespace subtrack::ui {

// Страница калькулятора, которая хранит текущий сценарий в памяти.
class ExpensesPage final : public QWidget {
public:
    // Собирает элементы страницы и подключает обработчики выбора.
    explicit ExpensesPage(QWidget *parent);

    // Принимает актуальный список подписок из главного окна.
    void setSubscriptions(const QList<Subscription> &items);

private:
    // Заполняет таблицу сценария подписками выбранной валюты.
    void showCurrency();

    // Пересчитывает суммы и обновляет итоги, экономию и диаграмму.
    void refreshCalculation();

    // Строит полосы по долям категорий в текущих расходах.
    void showCategories(const CurrencyExpenses &expenses, const QString &currency);

    // Список полученных подписок и ID, исключённые из сценария.
    QList<Subscription> subscriptions;
    QSet<qint64> excluded;

    // Фильтр валюты, таблица выбора и контейнер диаграммы.
    QComboBox *currencyBox;
    QTableWidget *choices;
    QVBoxLayout *chartRows;

    // Метки итогов и сравнения текущих расходов со сценарием.
    QLabel *monthlyAmount;
    QLabel *annualAmount;
    QLabel *currentMonthly;
    QLabel *currentAnnual;
    QLabel *scenarioMonthly;
    QLabel *scenarioAnnual;
    QLabel *savings;
    QLabel *calculationError;
};

} // namespace subtrack::ui
