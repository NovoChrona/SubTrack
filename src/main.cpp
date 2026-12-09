#include "database.h"
#include "ui/main_window.h"
#include "ui/widgets.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QMessageBox>
#include <QSqlDatabase>

// Подготавливает графическое приложение, подключает SQLite и открывает главное окно.
int main(int argc, char *argv[])
{
    // Имя приложения используется при выборе каталога данных. Стиль задаётся до создания окон.
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("SubTrack"));
    subtrack::ui::applyStyle(app);

    // Отдельный путь к базе можно передать для демонстрации или проверки.
    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Менеджер подписок SubTrack"));
    parser.addHelpOption();
    const QCommandLineOption databaseOption(
        QStringList{QStringLiteral("d"), QStringLiteral("database")},
        QStringLiteral("Путь к файлу SQLite."), QStringLiteral("path"));
    parser.addOption(databaseOption);
    parser.process(app);

    // До открытия интерфейса убеждаемся, что база доступна и схема готова.
    const QString path = subtrack::databasePath(parser.value(databaseOption));
    QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"));
    QString error;
    if (!subtrack::openDatabase(database, path, error)) {
        QMessageBox::critical(nullptr, QStringLiteral("SubTrack"), QStringLiteral("Не удалось открыть базу данных.\n%1").arg(error));
        return 1;
    }

    // Передаём настроенное соединение главному окну и запускаем цикл событий Qt.
    subtrack::ui::MainWindow window(database);
    window.show();
    return app.exec();
}
