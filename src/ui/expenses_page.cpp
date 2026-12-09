#include "expenses_page.h"
#include "widgets.h"

#include <QComboBox>
#include <QFrame>
#include <QGridLayout>
#include <QHeaderView>
#include <QLabel>
#include <QProgressBar>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

// Создаёт фильтр, карточки итогов, диаграмму и таблицу сценария отключения.
subtrack::ui::ExpensesPage::ExpensesPage(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(32, 32, 32, 28);
    layout->setSpacing(15);

    // В заголовке располагаем выбор валюты, для которой будут видны итоги.
    auto *header = new QHBoxLayout;
    header->addWidget(label(QStringLiteral("Калькулятор расходов"), this, QStringLiteral("heading")));
    header->addStretch();
    auto *currencyLabel = label(QStringLiteral("Валюта"), this, QStringLiteral("muted"));
    currencyBox = new QComboBox(this);
    currencyBox->setMinimumWidth(92);
    currencyLabel->setBuddy(currencyBox);
    header->addWidget(currencyLabel);
    header->addWidget(currencyBox);
    layout->addLayout(header);

    // Отдельные карточки показывают текущие среднемесячные и годовые расходы.
    auto *totals = new QHBoxLayout;
    auto *monthCard = card(this);
    auto *monthLayout = new QVBoxLayout(monthCard);
    monthLayout->setContentsMargins(18, 12, 18, 12);
    monthLayout->addWidget(label(QStringLiteral("В среднем за месяц"), monthCard, QStringLiteral("muted")));
    monthlyAmount = label({}, monthCard, QStringLiteral("figure"));
    monthLayout->addWidget(monthlyAmount);
    totals->addWidget(monthCard);
    auto *yearCard = card(this);
    auto *yearLayout = new QVBoxLayout(yearCard);
    yearLayout->setContentsMargins(18, 12, 18, 12);
    yearLayout->addWidget(label(QStringLiteral("За год"), yearCard, QStringLiteral("muted")));
    annualAmount = label({}, yearCard, QStringLiteral("figure"));
    yearLayout->addWidget(annualAmount);
    totals->addWidget(yearCard);
    layout->addLayout(totals);

    // Диаграмма прокручивается, если категорий больше, чем помещается в карточке.
    auto *details = new QHBoxLayout;
    details->setSpacing(15);
    auto *chartCard = card(this);
    auto *chartLayout = new QVBoxLayout(chartCard);
    chartLayout->setContentsMargins(16, 14, 16, 14);
    chartLayout->addWidget(label(QStringLiteral("Расходы по категориям"), chartCard, QStringLiteral("section")));
    chartLayout->addWidget(label(QStringLiteral("В среднем за месяц"), chartCard, QStringLiteral("muted")));
    auto *scroll = new QScrollArea(chartCard);
    scroll->setObjectName(QStringLiteral("chart"));
    scroll->viewport()->setObjectName(QStringLiteral("chartViewport"));
    scroll->setWidgetResizable(true);
    auto *chartContent = new QWidget;
    chartContent->setObjectName(QStringLiteral("chartContent"));
    chartRows = new QVBoxLayout(chartContent);
    chartRows->setContentsMargins(0, 8, 4, 0);
    chartRows->setSpacing(10);
    scroll->setWidget(chartContent);
    chartLayout->addWidget(scroll);
    chartCard->setFixedHeight(374);
    details->addWidget(chartCard, 1, Qt::AlignTop);

    // Сценарий позволяет исключить несколько подписок с помощью галочек.
    auto *scenario = card(this);
    auto *scenarioLayout = new QVBoxLayout(scenario);
    scenarioLayout->setContentsMargins(16, 14, 16, 14);
    scenarioLayout->setSpacing(9);
    scenarioLayout->addWidget(label(QStringLiteral("Сценарий отключения"), scenario, QStringLiteral("section")));
    auto *hint = label(QStringLiteral("Снимите галочки у подписок, которые хотите исключить из расчёта."),
        scenario, QStringLiteral("muted"));
    hint->setWordWrap(true);
    scenarioLayout->addWidget(hint);
    choices = table({QStringLiteral("Подписка"), QStringLiteral("Стоимость"), QStringLiteral("Статус")}, scenario);
    choices->setObjectName(QStringLiteral("expenseChoices"));
    choices->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    choices->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    scenarioLayout->addWidget(choices);

    // Ставим текущий итог и итог после отключений рядом для сравнения.
    auto *comparison = new QGridLayout;
    comparison->setHorizontalSpacing(12);
    comparison->setVerticalSpacing(8);
    comparison->addWidget(label(QStringLiteral("Период"), scenario, QStringLiteral("muted")), 0, 0);
    comparison->addWidget(label(QStringLiteral("Сейчас"), scenario, QStringLiteral("muted")), 0, 1);
    comparison->addWidget(label(QStringLiteral("После отключения"), scenario, QStringLiteral("muted")), 0, 2);
    comparison->addWidget(label(QStringLiteral("За месяц"), scenario), 1, 0);
    comparison->addWidget(label(QStringLiteral("За год"), scenario), 2, 0);
    currentMonthly = label({}, scenario, QStringLiteral("currentMonthly"));
    currentAnnual = label({}, scenario, QStringLiteral("currentAnnual"));
    comparison->addWidget(currentMonthly, 1, 1);
    comparison->addWidget(currentAnnual, 2, 1);
    scenarioMonthly = label({}, scenario, QStringLiteral("scenarioMonthly"));
    scenarioAnnual = label({}, scenario, QStringLiteral("scenarioAnnual"));
    comparison->addWidget(scenarioMonthly, 1, 2);
    comparison->addWidget(scenarioAnnual, 2, 2);
    scenarioLayout->addLayout(comparison);

    // Под сравнением показываем экономию или сообщение об ошибке расчёта.
    savings = label({}, scenario, QStringLiteral("savings"));
    savings->setWordWrap(true);
    scenarioLayout->addWidget(savings);
    calculationError = label({}, scenario, QStringLiteral("error"));
    calculationError->setWordWrap(true);
    calculationError->hide();
    scenarioLayout->addWidget(calculationError);
    details->addWidget(scenario, 1, Qt::AlignTop);
    layout->addLayout(details, 1);

    // Выбор валюты меняет набор строк, а галочки меняют только исключения сценария.
    connect(currencyBox, &QComboBox::currentIndexChanged, this, &ExpensesPage::showCurrency);
    connect(choices, &QTableWidget::itemChanged, this, [this](QTableWidgetItem *item) {
        if (item->column() != 0)
            return;
        // ID хранится в данных элемента и сохраняет связь с подпиской при изменении порядка строк.
        const qint64 id = item->data(Qt::UserRole).toLongLong();
        const bool checked = item->checkState() == Qt::Checked;
        if (checked)
            excluded.remove(id);
        else
            excluded.insert(id);
        choices->item(item->row(), 2)->setText(checked ? QStringLiteral("Активна") : QStringLiteral("Отключена"));
        refreshCalculation();
    });
    showCurrency();
}

// Заменяет исходные данные, очищает устаревшие исключения и обновляет выбор валюты.
void subtrack::ui::ExpensesPage::setSubscriptions(const QList<Subscription> &items)
{
    subscriptions = items;
    // Оставляем в сценарии только ID существующих активных подписок.
    QSet<qint64> activeIds;
    QSet<QString> currencies;
    for (const Subscription &item : subscriptions) {
        if (item.active) {
            activeIds.insert(item.id);
            currencies.insert(item.currency);
        }
    }
    excluded.intersect(activeIds);

    // Сохраняем выбранную валюту, если после обновления она ещё доступна.
    const QString selected = currencyBox->currentText();
    QStringList options = currencies.values();
    options.sort();
    {
        // Блокируем промежуточные события при очистке и заполнении списка валют.
        const QSignalBlocker blocker(currencyBox);
        currencyBox->clear();
        currencyBox->addItems(options);
        const int index = currencyBox->findText(selected);
        if (index >= 0)
            currencyBox->setCurrentIndex(index);
        currencyBox->setEnabled(!options.isEmpty());
    }
    showCurrency();
}

// Перестраивает строки сценария для выбранной валюты и обновляет результат.
void subtrack::ui::ExpensesPage::showCurrency()
{
    // Программная установка галочек не должна вызывать обработчик действия пользователя.
    const QSignalBlocker blocker(choices);
    choices->setRowCount(0);
    for (const Subscription &item : subscriptions) {
        if (!item.active || item.currency != currencyBox->currentText())
            continue;
        const int row = choices->rowCount();
        choices->insertRow(row);
        // Галочка означает, что активная подписка учитывается в сценарии.
        const bool checked = !excluded.contains(item.id);
        auto *choice = new QTableWidgetItem(item.name);
        choice->setFlags(choice->flags() | Qt::ItemIsUserCheckable);
        choice->setData(Qt::UserRole, item.id);
        choice->setCheckState(checked ? Qt::Checked : Qt::Unchecked);
        const QString period = item.period == BillingPeriod::Monthly ? QStringLiteral("/мес.") : QStringLiteral("/год");
        choices->setItem(row, 0, choice);
        choices->setItem(row, 1, new QTableWidgetItem(moneyText(item.priceMinor, item.currency) + period));
        choices->setItem(row, 2, new QTableWidgetItem(checked ? QStringLiteral("Активна") : QStringLiteral("Отключена")));
    }
    // Ограничиваем высоту таблицы, чтобы длинный список не растягивал страницу.
    const int contentHeight = choices->horizontalHeader()->sizeHint().height()
        + choices->rowCount() * choices->verticalHeader()->defaultSectionSize() + 5;
    choices->setFixedHeight(std::clamp(contentHeight, 82, 200));
    refreshCalculation();
}

// Передаёт данные калькулятору и отображает текущие расходы и результат сценария.
void subtrack::ui::ExpensesPage::refreshCalculation()
{
    // В одной карточке показываются только расходы выбранной валюты.
    const QString currency = currencyBox->currentText();
    QList<Subscription> selected;
    for (const Subscription &item : subscriptions) {
        if (item.active && item.currency == currency)
            selected.append(item);
    }
    // Для валюты без результата отображаем прочерк вместо суммы.
    const auto totals = calculateExpenses(selected, excluded);
    const bool hasCurrency = totals && totals->contains(currency);
    const CurrencyExpenses data = hasCurrency ? totals->value(currency) : CurrencyExpenses{};
    const auto display = [&](qint64 amount) {
        return hasCurrency ? moneyText(amount, currency) : QStringLiteral("—");
    };
    // От годовых сумм получаем среднемесячные, затем обновляем обе колонки сравнения.
    const qint64 monthly = monthlyAverage(data.annualMinor);
    const qint64 remainingMonthly = monthlyAverage(data.scenarioAnnualMinor);
    const QString month = display(monthly);
    const QString year = display(data.annualMinor);
    monthlyAmount->setText(month);
    annualAmount->setText(year);
    currentMonthly->setText(month);
    currentAnnual->setText(year);
    scenarioMonthly->setText(display(remainingMonthly));
    scenarioAnnual->setText(display(data.scenarioAnnualMinor));
    // Экономия равна разнице между текущими расходами и сценарием.
    const qint64 annualSavings = data.annualMinor - data.scenarioAnnualMinor;
    savings->setText(hasCurrency
        ? QStringLiteral("Экономия: %1 в месяц · %2 в год").arg(display(monthly - remainingMonthly), display(annualSavings))
        : QString());
    calculationError->setText(QStringLiteral("Сумма расходов слишком велика для расчёта."));
    calculationError->setVisible(!totals);
    showCategories(data, currency);
}

// Обновляет диаграмму текущих расходов по категориям выбранной валюты.
void subtrack::ui::ExpensesPage::showCategories(const CurrencyExpenses &expenses, const QString &currency)
{
    // Удаляем предыдущие виджеты и элементы раскладки перед построением диаграммы.
    QWidget *content = chartRows->parentWidget();
    while (QLayoutItem *entry = chartRows->takeAt(0)) {
        delete entry->widget();
        delete entry;
    }

    // Для пустого набора категорий показываем подсказку вместо полос.
    const auto &categories = expenses.annualByCategory;
    if (categories.isEmpty()) {
        chartRows->addWidget(label(QStringLiteral("Нет данных для диаграммы."), content, QStringLiteral("muted")));
        chartRows->addStretch();
        return;
    }

    // Полоса показывает долю категории в общей сумме. Шкала от 0 до 1000 даёт шаг в одну десятую процента.
    const qint64 total = expenses.annualMinor;
    for (auto it = categories.cbegin(); it != categories.cend(); ++it) {
        auto *caption = label(QStringLiteral("%1 · %2").arg(it.key(), moneyText(monthlyAverage(it.value()), currency)), content);
        caption->setWordWrap(true);
        chartRows->addWidget(caption);
        auto *bar = new QProgressBar(content);
        bar->setFixedHeight(8);
        bar->setTextVisible(false);
        bar->setRange(0, 1000);
        const int fill = total > 0 ? static_cast<int>(1000.0L * it.value() / total) : 0;
        bar->setValue(fill);
        chartRows->addWidget(bar);
    }
    chartRows->addStretch();
}
