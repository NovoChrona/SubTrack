#pragma once

#include <QString>
#include <QStringList>

class QDate;
class QFrame;
class QLabel;
class QPushButton;
class QTableWidget;
class QWidget;

namespace subtrack::ui {

QString stylesheet();
QFrame *card(QWidget *parent);
QLabel *label(const QString &text, QWidget *parent, const QString &style = {});
QPushButton *button(const QString &text, QWidget *parent, const QString &style = {});
QTableWidget *table(const QStringList &headers, QWidget *parent);
QString moneyText(qint64 minor, const QString &currency);
QString dateText(const QDate &date);

} // пространство имён subtrack::ui
