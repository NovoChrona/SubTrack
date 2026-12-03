#include "widgets.h"

#include <QApplication>
#include <QColor>
#include <QDate>
#include <QFrame>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QPalette>
#include <QPushButton>
#include <QTableWidget>

// Настраивает единое оформление виджетов и всплывающих элементов.
void subtrack::ui::applyStyle(QApplication &app)
{
    app.setStyle(QStringLiteral("Fusion"));

    // Всплывающие списки и календарь используют палитру приложения.
    const QColor surface(Qt::white);
    QPalette palette(QColor(0xF4, 0xF6, 0xFA), surface);
    palette.setColor(QPalette::Base, surface);
    palette.setColor(QPalette::Highlight, QColor(0x25, 0x63, 0xEB));
    palette.setColor(QPalette::HighlightedText, surface);
    app.setPalette(palette);

    // QSS задаёт оформление окон, карточек, таблиц и состояний элементов управления.
    // Селекторы с # выбирают роль по имени объекта, заданному при создании виджета.
    app.setStyleSheet(QString::fromLatin1(R"qss(
        QWidget { font-family: "Segoe UI"; font-size: 14px; color: #1E293B; }
        QMainWindow, QDialog, QStackedWidget { background: #F4F6FA; }
        QMessageBox { background: #FFFFFF; }
        QFrame#card { background: #FFFFFF; border: 1px solid #E2E8F0; border-radius: 12px; }
        QFrame#sidebar { background: #FFFFFF; border-right: 1px solid #E2E8F0; }
        QLabel#heading { font-size: 32px; font-weight: 700; }
        QLabel#section { font-size: 19px; font-weight: 700; }
        QLabel#brand { font-size: 23px; font-weight: 700; color: #2563EB; }
        QLabel#muted { color: #64748B; }
        QLabel#error { color: #B42318; }
        QLabel#figure { font-size: 28px; font-weight: 700; }
        QLabel#savings { color: #166047; font-weight: 700; }
        QPushButton {
            min-height: 32px; padding: 2px 12px; font-weight: 600;
            background: #FFFFFF; border: 1px solid #E2E8F0; border-radius: 7px;
        }
        QPushButton:hover { background: #F4F6FA; }
        QPushButton:focus { border-color: #2563EB; }
        QPushButton#primary { color: #FFFFFF; background: #2563EB; border-color: #2563EB; min-height: 37px; }
        QPushButton#primary:hover { background: #1D4ED8; }
        QPushButton#primary:focus { border: 2px solid #1E3A8A; }
        QPushButton#danger { color: #B42318; border-color: #F1CCC8; }
        QPushButton#danger:hover { background: #FFF1F0; }
        QPushButton#edit, QPushButton#link { color: #2563EB; }
        QPushButton#link { border-color: transparent; }
        QPushButton#link:focus { border-color: #2563EB; }
        QPushButton#nav { text-align: left; border: 1px solid transparent; padding-left: 12px; }
        QPushButton#nav:checked { background: #EBF2FF; color: #2563EB; }
        QPushButton#nav:focus { border-color: #2563EB; }
        QPushButton:disabled { color: #64748B; background: #F1F5F9; }
        QLineEdit, QComboBox, QDateEdit {
            background: #FFFFFF; border: 1px solid #E2E8F0; border-radius: 7px;
            min-height: 37px; padding: 0 9px; selection-background-color: #2563EB;
        }
        QLineEdit:focus, QComboBox:focus, QDateEdit:focus { border-color: #2563EB; }
        QComboBox QLineEdit { border: none; padding: 0; }
        QTableWidget {
            background: #FFFFFF; alternate-background-color: #F8FAFC; border: none;
            gridline-color: #E2E8F0; selection-background-color: #EBF2FF; selection-color: #1E293B;
        }
        QHeaderView::section {
            color: #64748B; background: #F4F6FA; border: none;
            padding: 7px 5px; font-weight: 600;
        }
        QProgressBar { border: none; border-radius: 4px; background: #EBF2FF; }
        QProgressBar::chunk { border-radius: 4px; background: #2563EB; }
        QScrollArea#chart, QWidget#chartViewport, QWidget#chartContent { border: none; background: #FFFFFF; }
        QStatusBar { background: #FFFFFF; color: #166047; }
    )qss"));
}

// Помечает контейнер именем card, по которому QSS оформляет фон и границу.
QFrame *subtrack::ui::card(QWidget *parent)
{
    auto *frame = new QFrame(parent);
    frame->setObjectName(QStringLiteral("card"));
    return frame;
}

// Создаёт метку и отображает переданный текст в буквальном виде, включая ввод пользователя.
QLabel *subtrack::ui::label(const QString &text, QWidget *parent, const QString &style)
{
    auto *widget = new QLabel(text, parent);
    widget->setTextFormat(Qt::PlainText);
    widget->setObjectName(style);
    return widget;
}

// Создаёт кнопку и привязывает её к визуальной роли, например primary или danger.
QPushButton *subtrack::ui::button(const QString &text, QWidget *parent, const QString &style)
{
    auto *widget = new QPushButton(text, parent);
    widget->setObjectName(style);
    return widget;
}

// Создаёт таблицу с одинаковым оформлением для подписок, сценария и уведомлений.
QTableWidget *subtrack::ui::table(const QStringList &headers, QWidget *parent)
{
    // Ширина столбцов по умолчанию подстраивается под доступное место.
    auto *widget = new QTableWidget(0, static_cast<int>(headers.size()), parent);
    widget->setHorizontalHeaderLabels(headers);
    widget->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    widget->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    widget->verticalHeader()->hide();
    // Данные изменяются через отдельные кнопки и галочки, а строки выбираются целиком.
    widget->setEditTriggers(QAbstractItemView::NoEditTriggers);
    widget->setSelectionBehavior(QAbstractItemView::SelectRows);
    widget->setSelectionMode(QAbstractItemView::SingleSelection);
    widget->setAlternatingRowColors(true);
    widget->setShowGrid(false);
    return widget;
}

// Форматирует сумму с разделением разрядов, двумя знаками после запятой и обозначением валюты.
QString subtrack::ui::moneyText(qint64 minor, const QString &currency)
{
    // Выделяем целую и дробную части целочисленно, чтобы сохранить точность суммы.
    const QLocale locale(QLocale::Russian, QLocale::Russia);
    const QString whole = locale.toString(minor / 100);
    const QString fraction = QString::number(minor % 100).rightJustified(2, QLatin1Char('0'));
    const QString unit = currency == QStringLiteral("RUB") ? QStringLiteral("₽") : currency;
    return QStringLiteral("%1,%2 %3").arg(whole, fraction, unit);
}

// Переводит дату в формат интерфейса и показывает прочерк при отсутствии даты.
QString subtrack::ui::dateText(const QDate &date)
{
    return date.isValid() ? date.toString(QStringLiteral("dd.MM.yyyy")) : QStringLiteral("—");
}
