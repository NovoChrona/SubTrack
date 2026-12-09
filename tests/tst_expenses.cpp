#include "expenses.h"

#include <QTest>

#include <limits>

namespace {

using subtrack::BillingPeriod;
using subtrack::Subscription;

Subscription subscription(qint64 id, qint64 price, BillingPeriod period = BillingPeriod::Monthly,
    const QString &category = QStringLiteral("Video"), const QString &currency = QStringLiteral("RUB"),
    bool active = true)
{
    Subscription item;
    item.id = id;
    item.priceMinor = price;
    item.period = period;
    item.category = category;
    item.currency = currency;
    item.active = active;
    return item;
}

} // namespace

class ExpensesTest : public QObject {
    Q_OBJECT

private slots:
    void monthlyAverage_data();
    void monthlyAverage();
    void totalsByCurrencyAndCategory();
    void exclusionScenario_data();
    void exclusionScenario();
    void emptyAndInactive();
    void rejectsInvalidTotals_data();
    void rejectsInvalidTotals();
    void acceptsMaximumAnnualTotal();
};

// CALC-01. Проверяем переход через половину минимальной единицы и точное деление.
void ExpensesTest::monthlyAverage_data()
{
    QTest::addColumn<qint64>("annual");
    QTest::addColumn<qint64>("expected");
    QTest::newRow("zero") << qint64{0} << qint64{0};
    QTest::newRow("below-half") << qint64{5} << qint64{0};
    QTest::newRow("at-half") << qint64{6} << qint64{1};
    QTest::newRow("exact") << qint64{120000} << qint64{10000};
    QTest::newRow("with-remainder") << qint64{18} << qint64{2};
}

void ExpensesTest::monthlyAverage()
{
    QFETCH(qint64, annual);
    QFETCH(qint64, expected);
    QCOMPARE(subtrack::monthlyAverage(annual), expected);
}

// CALC-02. Валюты считаются отдельно, а одинаковые категории суммируются.
void ExpensesTest::totalsByCurrencyAndCategory()
{
    const QList<Subscription> items{
        subscription(1, 30000),
        subscription(2, 120000, BillingPeriod::Yearly, QStringLiteral("Cloud")),
        subscription(3, 6000, BillingPeriod::Yearly),
        subscription(4, 500, BillingPeriod::Monthly, QStringLiteral("Music"), QStringLiteral("USD")),
        subscription(5, 70000, BillingPeriod::Monthly, QStringLiteral("Video"), QStringLiteral("RUB"), false),
    };

    const auto totals = subtrack::calculateExpenses(items, {});
    QVERIFY(totals.has_value());
    QCOMPARE(totals->size(), 2);
    QVERIFY(totals->contains(QStringLiteral("RUB")));
    QVERIFY(totals->contains(QStringLiteral("USD")));

    const auto rub = totals->value(QStringLiteral("RUB"));
    QCOMPARE(rub.annualMinor, qint64{486000});
    QCOMPARE(rub.scenarioAnnualMinor, qint64{486000});
    QCOMPARE(rub.annualByCategory.size(), 2);
    QCOMPARE(rub.annualByCategory.value(QStringLiteral("Video")), qint64{366000});
    QCOMPARE(rub.annualByCategory.value(QStringLiteral("Cloud")), qint64{120000});
    QCOMPARE(subtrack::monthlyAverage(rub.annualMinor), qint64{40500});

    const auto usd = totals->value(QStringLiteral("USD"));
    QCOMPARE(usd.annualMinor, qint64{6000});
    QCOMPARE(usd.scenarioAnnualMinor, qint64{6000});
    QCOMPARE(usd.annualByCategory.value(QStringLiteral("Music")), qint64{6000});
}

// CALC-03. Сценарий меняет отдельный итог, сохраняя исходные суммы и категории.
void ExpensesTest::exclusionScenario_data()
{
    QTest::addColumn<QSet<qint64>>("excluded");
    QTest::addColumn<qint64>("expected");
    QTest::newRow("two") << QSet<qint64>{1, 2} << qint64{36000};
    QTest::newRow("all") << QSet<qint64>{1, 2, 3} << qint64{0};
    QTest::newRow("unknown-id") << QSet<qint64>{99} << qint64{72000};
}

void ExpensesTest::exclusionScenario()
{
    QFETCH(QSet<qint64>, excluded);
    QFETCH(qint64, expected);
    const QList<Subscription> items{
        subscription(1, 1000),
        subscription(2, 2000),
        subscription(3, 36000, BillingPeriod::Yearly),
    };

    const auto totals = subtrack::calculateExpenses(items, excluded);
    QVERIFY(totals.has_value());
    const auto rub = totals->value(QStringLiteral("RUB"));
    QCOMPARE(rub.annualMinor, qint64{72000});
    QCOMPARE(rub.scenarioAnnualMinor, expected);
    QCOMPARE(rub.annualByCategory.value(QStringLiteral("Video")), qint64{72000});
}

// CALC-04. Пустой и полностью неактивный список дают пустой результат.
void ExpensesTest::emptyAndInactive()
{
    const auto empty = subtrack::calculateExpenses({}, {});
    QVERIFY(empty.has_value());
    QVERIFY(empty->isEmpty());

    auto inactive = subscription(1, 1000);
    inactive.active = false;
    const auto totals = subtrack::calculateExpenses({inactive}, {});
    QVERIFY(totals.has_value());
    QVERIFY(totals->isEmpty());
}

// CALC-05. Сумма должна помещаться в qint64 на каждом шаге.
void ExpensesTest::rejectsInvalidTotals_data()
{
    constexpr auto max = std::numeric_limits<qint64>::max();
    QTest::addColumn<qint64>("first");
    QTest::addColumn<bool>("monthly");
    QTest::addColumn<qint64>("second");
    QTest::newRow("negative-price") << qint64{-1} << false << qint64{0};
    QTest::newRow("multiplication-overflow") << (max / 12 + 1) << true << qint64{0};
    QTest::newRow("addition-overflow") << max << false << qint64{1};
}

void ExpensesTest::rejectsInvalidTotals()
{
    QFETCH(qint64, first);
    QFETCH(bool, monthly);
    QFETCH(qint64, second);
    const QList<Subscription> items{
        subscription(1, first, monthly ? BillingPeriod::Monthly : BillingPeriod::Yearly),
        subscription(2, second, BillingPeriod::Yearly),
    };
    QVERIFY(!subtrack::calculateExpenses(items, {}).has_value());
}

// CALC-06. Максимальная представимая годовая сумма и нулевая цена допустимы.
void ExpensesTest::acceptsMaximumAnnualTotal()
{
    constexpr auto max = std::numeric_limits<qint64>::max();
    const auto totals = subtrack::calculateExpenses({
        subscription(1, max, BillingPeriod::Yearly),
        subscription(2, 0, BillingPeriod::Monthly, QStringLiteral("Free"), QStringLiteral("USD")),
    }, {});
    QVERIFY(totals.has_value());
    QVERIFY(totals->contains(QStringLiteral("USD")));
    QCOMPARE(totals->value(QStringLiteral("RUB")).annualMinor, max);
    QCOMPARE(totals->value(QStringLiteral("USD")).annualMinor, qint64{0});
}

QTEST_APPLESS_MAIN(ExpensesTest)
#include "tst_expenses.moc"
