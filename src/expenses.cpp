#include "expenses.h"

#include <limits>

namespace {

constexpr qint64 monthsPerYear = 12;

} // анонимное пространство имён

qint64 subtrack::monthlyAverage(qint64 annualMinor)
{
    return annualMinor / monthsPerYear + (annualMinor % monthsPerYear >= monthsPerYear / 2 ? 1 : 0);
}

std::optional<QMap<QString, subtrack::CurrencyExpenses>> subtrack::calculateExpenses(
    const QList<Subscription> &subscriptions, const QSet<qint64> &excluded)
{
    constexpr qint64 maxAmount = std::numeric_limits<qint64>::max();
    QMap<QString, CurrencyExpenses> result;
    for (const Subscription &subscription : subscriptions) {
        if (!subscription.active)
            continue;

        const qint64 payments = subscription.period == BillingPeriod::Monthly ? monthsPerYear : 1;
        if (subscription.priceMinor < 0 || subscription.priceMinor > maxAmount / payments)
            return std::nullopt;
        const qint64 annual = subscription.priceMinor * payments;
        CurrencyExpenses &currency = result[subscription.currency];
        if (annual > maxAmount - currency.annualMinor)
            return std::nullopt;

        currency.annualMinor += annual;
        currency.annualByCategory[subscription.category] += annual;
        if (!excluded.contains(subscription.id))
            currency.scenarioAnnualMinor += annual;
    }
    return result;
}
