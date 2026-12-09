#include "subscription_dialog.h"
#include "widgets.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QVBoxLayout>

#include <limits>

namespace {

// Разбирает неотрицательную цену и возвращает сумму в минимальных единицах.
std::optional<qint64> parseMinorUnits(QString amount)
{
    // Принимаем запятую или точку и до двух знаков после разделителя.
    static const QRegularExpression format(QStringLiteral("^([0-9]+)(?:[.,]([0-9]{1,2}))?$"));
    const QRegularExpressionMatch match = format.match(amount.trimmed());
    if (!match.hasMatch())
        return std::nullopt;

    // Дополняем дробную часть нулём справа и проверяем предел qint64 до умножения.
    bool wholeOk = false;
    const qint64 whole = match.captured(1).toLongLong(&wholeOk);
    const int fraction = match.captured(2).leftJustified(2, QLatin1Char('0')).toInt();
    if (!wholeOk || whole > (std::numeric_limits<qint64>::max() - fraction) / 100)
        return std::nullopt;
    return whole * 100 + fraction;
}

} // namespace

// Строит одну форму для новой и уже сохранённой подписки.
subtrack::ui::SubscriptionDialog::SubscriptionDialog(const QSqlDatabase &database, qint64 userId,
    const Subscription *existing, QWidget *parent)
    : QDialog(parent), database(database), userId(userId)
{
    // ID существующей подписки определяет операцию сохранения.
    if (existing)
        subscriptionId = existing->id;

    setWindowTitle(existing ? QStringLiteral("Редактировать подписку") : QStringLiteral("Добавить подписку"));
    setMinimumWidth(510);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(26, 22, 26, 24);
    layout->setSpacing(13);
    layout->addWidget(label(windowTitle(), this, QStringLiteral("section")));

    // Название и стоимость вводятся вручную.
    name = new QLineEdit(this);
    name->setObjectName(QStringLiteral("subscriptionName"));
    name->setPlaceholderText(QStringLiteral("Например, Музыка Плюс"));
    amount = new QLineEdit(this);
    amount->setObjectName(QStringLiteral("subscriptionAmount"));
    amount->setPlaceholderText(QStringLiteral("0,00"));
    // Для категории и валюты есть подсказки и возможность ввести собственное значение.
    category = new QComboBox(this);
    category->setObjectName(QStringLiteral("subscriptionCategory"));
    category->setEditable(true);
    category->setInsertPolicy(QComboBox::NoInsert);
    category->addItems({QStringLiteral("Видео"), QStringLiteral("Музыка"), QStringLiteral("Хранилище"),
        QStringLiteral("Образование"), QStringLiteral("Здоровье"), QStringLiteral("Другое")});
    category->setCurrentIndex(-1);
    category->lineEdit()->setPlaceholderText(QStringLiteral("Выберите или введите категорию"));
    currency = new QComboBox(this);
    currency->setObjectName(QStringLiteral("subscriptionCurrency"));
    currency->setEditable(true);
    currency->setInsertPolicy(QComboBox::NoInsert);
    currency->addItems({QStringLiteral("RUB"), QStringLiteral("USD"), QStringLiteral("EUR")});
    // Период выбирается из двух вариантов. QDateEdit позволяет выбрать дату в календаре.
    period = new QComboBox(this);
    period->setObjectName(QStringLiteral("subscriptionPeriod"));
    period->addItems({QStringLiteral("Ежемесячно"), QStringLiteral("Ежегодно")});
    date = new QDateEdit(QDate::currentDate(), this);
    date->setObjectName(QStringLiteral("nextPaymentDate"));
    date->setDisplayFormat(QStringLiteral("dd.MM.yyyy"));
    date->setDateRange(QDate(1, 1, 1), QDate(9999, 12, 31));
    date->setCalendarPopup(true);
    active = new QCheckBox(QStringLiteral("Подписка активна"), this);
    active->setObjectName(QStringLiteral("subscriptionActive"));
    active->setChecked(true);

    // При редактировании заполняем каждое поле сохранённым значением.
    if (existing) {
        name->setText(existing->name);
        const QString fraction = QString::number(existing->priceMinor % 100).rightJustified(2, QLatin1Char('0'));
        amount->setText(QStringLiteral("%1,%2").arg(QString::number(existing->priceMinor / 100), fraction));
        category->setCurrentText(existing->category);
        currency->setCurrentText(existing->currency);
        period->setCurrentIndex(existing->period == BillingPeriod::Monthly ? 0 : 1);
        date->setDate(existing->nextPayment);
        active->setChecked(existing->active);
    }

    // Собираем подписи и поля в общую форму.
    auto *form = new QFormLayout;
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->setSpacing(10);
    form->addRow(QStringLiteral("Название"), name);
    form->addRow(QStringLiteral("Стоимость"), amount);
    form->addRow(QStringLiteral("Валюта"), currency);
    form->addRow(QStringLiteral("Периодичность"), period);
    form->addRow(QStringLiteral("Следующий платёж"), date);
    form->addRow(QStringLiteral("Категория"), category);
    form->addRow(QString(), active);
    layout->addLayout(form);

    // Ошибка остаётся внутри формы, чтобы пользователь мог исправить введённые данные.
    errorLabel = label({}, this, QStringLiteral("error"));
    errorLabel->setWordWrap(true);
    errorLabel->hide();
    layout->addWidget(errorLabel);

    // Отмена закрывает диалог, сохранение запускает проверку и запрос к базе.
    auto *actions = new QHBoxLayout;
    actions->addStretch();
    auto *cancel = button(QStringLiteral("Отмена"), this);
    auto *saveButton = button(QStringLiteral("Сохранить"), this, QStringLiteral("primary"));
    saveButton->setDefault(true);
    actions->addWidget(cancel);
    actions->addWidget(saveButton);
    layout->addLayout(actions);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(saveButton, &QPushButton::clicked, this, &SubscriptionDialog::save);
    name->setFocus();
}

// Преобразует значения формы в подписку и вызывает подходящую операцию с базой.
void subtrack::ui::SubscriptionDialog::save()
{
    QString error;
    const auto priceMinor = parseMinorUnits(amount->text());
    if (!priceMinor) {
        error = QStringLiteral("Введите стоимость, например 299,00. Допускаются до двух знаков после запятой.");
        amount->setFocus();
    } else {
        // Нормализуем код валюты и переводим выбор периодичности в BillingPeriod.
        Subscription item;
        item.id = subscriptionId.value_or(0);
        item.name = name->text();
        item.category = category->currentText();
        item.currency = currency->currentText().trimmed().toUpper();
        item.priceMinor = *priceMinor;
        item.period = period->currentIndex() == 0 ? BillingPeriod::Monthly : BillingPeriod::Yearly;
        item.nextPayment = date->date();
        item.active = active->isChecked();

        // Закрываем форму с результатом Accepted только после успешной записи.
        const bool saved = subscriptionId
            ? updateSubscription(database, userId, item, error)
            : addSubscription(database, userId, item, error);
        if (saved) {
            accept();
            return;
        }
    }
    errorLabel->setText(error);
    errorLabel->show();
}
