#pragma once

#include <QString>
#include <QStringList>

class QApplication;
class QDate;
class QFrame;
class QLabel;
class QPushButton;
class QTableWidget;
class QWidget;

namespace subtrack::ui {

// Настраивает стиль, палитру и таблицу стилей для всего приложения.
void applyStyle(QApplication &app);

// Создаёт рамку для группы элементов с оформлением карточки.
QFrame *card(QWidget *parent);

// Создаёт текстовую метку. Имя style выбирает оформление в таблице стилей.
QLabel *label(const QString &text, QWidget *parent, const QString &style = {});

// Создаёт кнопку с указанной подписью и визуальной ролью.
QPushButton *button(const QString &text, QWidget *parent, const QString &style = {});

// Создаёт таблицу с общими правилами отображения и выбора строк.
QTableWidget *table(const QStringList &headers, QWidget *parent);

// Форматирует сумму из минимальных единиц для отображения в интерфейсе.
QString moneyText(qint64 minor, const QString &currency);

// Отображает дату в формате ДД.ММ.ГГГГ или прочерк для некорректного значения.
QString dateText(const QDate &date);

} // namespace subtrack::ui
