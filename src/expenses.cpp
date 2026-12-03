#include "expenses.h"

#include <limits>

namespace {

// Количество платежей за год для ежемесячного тарифа.
constexpr qint64 monthsPerYear = 12;

} // namespace

// Округляет среднемесячные расходы по остатку от целочисленного деления.
qint64 subtrack::monthlyAverage(qint64 annualMinor)
{
    return annualMinor / monthsPerYear + (annualMinor % monthsPerYear >= monthsPerYear / 2 ? 1 : 0);
}

// Суммирует расходы активных подписок и отдельно считает результат сценария.
std::optional<QMap<QString, subtrack::CurrencyExpenses>> subtrack::calculateExpenses(
    const QList<Subscription> &subscriptions, const QSet<qint64> &excluded)
{
    // Храним отдельный итог для каждой валюты.
    constexpr qint64 maxAmount = std::numeric_limits<qint64>::max();
    QMap<QString, CurrencyExpenses> result;
    for (const Subscription &subscription : subscriptions) {
        if (!subscription.active)
            continue;

        // Приводим стоимость к годовому расходу и проверяем переполнение до умножения.
        const qint64 payments = subscription.period == BillingPeriod::Monthly ? monthsPerYear : 1;
        if (subscription.priceMinor < 0 || subscription.priceMinor > maxAmount / payments)
            return std::nullopt;
        const qint64 annual = subscription.priceMinor * payments;
        // Годовой итог должен помещаться в qint64 после добавления новой суммы.
        CurrencyExpenses &currency = result[subscription.currency];
        if (annual > maxAmount - currency.annualMinor)
            return std::nullopt;

        // Исключения меняют только итог сценария. Диаграмма показывает текущие расходы.
        currency.annualMinor += annual;
        currency.annualByCategory[subscription.category] += annual;
        if (!excluded.contains(subscription.id))
            currency.scenarioAnnualMinor += annual;
    }
    return result;
}
