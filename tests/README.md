# Тестирование SubTrack

Проект этапа 4 начинается с [собственного CMakeLists.txt](CMakeLists.txt). Он собирает нужные исходники из `src` и запускает три программы Qt Test. [Тест-кейсы с ожидаемыми результатами](test-cases.md)

| Программа | Проверки |
|---|---|
| `tst_expenses` | Модульные тесты расчёта расходов со входными данными в памяти |
| `tst_storage` | Интеграционные тесты регистрации, входа, подписок и уведомлений на SQLite |
| `tst_ui` | Сценарии Qt Widgets с действиями через формы, кнопки и клавиатуру |

[TestDatabase](test_database.h) создаёт временный файл SQLite и отдельное именованное соединение для каждого случая. Схему подготавливает штатная функция приложения `openDatabase()`. После проверки соединение закрывается и временный каталог удаляется. Тесты интерфейса запускаются на платформе `offscreen`.

## Запуск из PowerShell

Команды рассчитаны на Windows с Qt 6.12.0 MinGW 64-bit, CMake и Ninja. При другой установке поправьте пути к комплекту Qt.

```powershell
Set-Location 'C:\SubTrack\SubTrack-core\tests'
$qtKit = 'C:\Qt\6.12.0\mingw_64'
$env:Path = "C:\Qt\Tools\mingw1310_64\bin;C:\Qt\Tools\Ninja;$qtKit\bin;$env:Path"
$env:QT_QPA_FONTDIR = Join-Path $env:SystemRoot 'Fonts'
cmake -S . -B ../build/stage4-tests -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$qtKit"
cmake --build ../build/stage4-tests
ctest --test-dir ../build/stage4-tests --output-on-failure --no-tests=error
```

Для просмотра каждого результата добавьте `-V` к команде CTest. Для запуска одной группы используйте фильтр, например `ctest --test-dir ../build/stage4-tests -R '^tst_storage$' -V`.

## Запуск из Qt Creator

Откройте `tests/CMakeLists.txt` как отдельный проект, выберите тот же комплект Qt и соберите его. CTest можно вызвать из терминала с параметром `--test-dir`, указав каталог сборки этого проекта.

## Результаты проверки

9 декабря 2026 года проект тестов собран в режиме Release на Windows с Qt 6.12.0 и MinGW 13.1.0.

| Набор | Тест-кейсы | Пройдено с учётом вариантов данных |
|---|---:|---:|
| Калькулятор | 6 | 14 |
| SQLite | 11 | 19 |
| Интерфейс | 6 | 6 |
| Всего | 23 | 39 |

CTest подтвердил прохождение всех трёх программ. Для каждого набора также прошла серия из трёх запусков с параметрами `--repeat until-fail:3 -j 3`. В таблицу входят сценарии и варианты данных, служебные действия настройки и очистки не учтены.
