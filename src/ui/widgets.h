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

void applyStyle(QApplication &app);
QFrame *card(QWidget *parent);
QLabel *label(const QString &text, QWidget *parent, const QString &style = {});
QPushButton *button(const QString &text, QWidget *parent, const QString &style = {});
QTableWidget *table(const QStringList &headers, QWidget *parent);
QString moneyText(qint64 minor, const QString &currency);
QString dateText(const QDate &date);

} // пространство имён subtrack::ui
