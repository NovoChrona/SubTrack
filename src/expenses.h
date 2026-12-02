#pragma once

#include "subscriptions.h"

#include <QMap>
#include <QSet>

#include <optional>

namespace subtrack {

// Суммы хранятся в минимальных единицах указанной валюты.
struct CurrencyExpenses {
    qint64 annualMinor = 0;
    qint64 scenarioAnnualMinor = 0;
    QMap<QString, qint64> annualByCategory;
};

// Делит годовую сумму на 12 и округляет до ближайшей минимальной единицы.
qint64 monthlyAverage(qint64 annualMinor);

// В сценарии расход считается без подписок из excluded.
// При некорректной сумме или переполнении возвращается std::nullopt.
std::optional<QMap<QString, CurrencyExpenses>> calculateExpenses(
    const QList<Subscription> &subscriptions, const QSet<qint64> &excluded);

} // пространство имён subtrack
