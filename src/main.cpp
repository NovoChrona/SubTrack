#include "database.h"
#include "ui/main_window.h"
#include "ui/widgets.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QMessageBox>
#include <QSqlDatabase>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("SubTrack"));
    app.setStyle(QStringLiteral("Fusion"));
    app.setStyleSheet(subtrack::ui::stylesheet());

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Менеджер подписок SubTrack"));
    parser.addHelpOption();
    const QCommandLineOption databaseOption(
        QStringList{QStringLiteral("d"), QStringLiteral("database")},
        QStringLiteral("Путь к файлу SQLite."), QStringLiteral("path"));
    parser.addOption(databaseOption);
    parser.process(app);

    const QString path = subtrack::databasePath(parser.value(databaseOption));
    QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"));
    QString error;
    if (!subtrack::openDatabase(database, path, error)) {
        QMessageBox::critical(nullptr, QStringLiteral("SubTrack"), QStringLiteral("Не удалось открыть базу данных.\n%1").arg(error));
        return 1;
    }

    subtrack::ui::MainWindow window(database);
    window.show();
    return app.exec();
}
