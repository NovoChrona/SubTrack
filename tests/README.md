# Тестирование SubTrack

Проект этапа 4 начинается с [собственного CMakeLists.txt](CMakeLists.txt). Он собирает нужные исходники из `src` и запускает три программы Qt Test. [Тест-кейсы с ожидаемыми результатами](test-cases.md)

| Программа | Проверки |
|---|---|
| `tst_expenses` | Модульные тесты расчёта расходов со входными данными в памяти |
| `tst_storage` | Интеграционные тесты регистрации, входа, подписок и уведомлений на SQLite |
| `tst_ui` | Сценарии Qt Widgets с действиями через формы, кнопки и клавиатуру |

[TestDatabase](test_database.h) создаёт временный файл SQLite и отдельное именованное соединение для каждого случая. Схему подготавливает штатная функция приложения `openDatabase()`. После проверки соединение закрывается и временный каталог удаляется. Тесты интерфейса запускаются на платформе `offscreen`.

## Подготовка на Windows

Для сборки нужны Qt 6 с модулями Core, SQL, Widgets и Test, совместимый компилятор C++17 и CMake 3.21 или новее. Для команд ниже установите в Qt Online Installer комплект **Qt 6 MinGW 64-bit**, соответствующий ему MinGW и Ninja. Путь к комплекту и компилятору можно посмотреть в настройках Kits в Qt Creator.

Проверьте доступность CMake и CTest в PowerShell.

```powershell
cmake --version
ctest --version
```

Если команды отсутствуют, установите CMake через WinGet, откройте новое окно PowerShell и повторите проверку. Если WinGet недоступен, скачайте установщик CMake `.msi` для Windows и выберите добавление CMake в `PATH`. [Документация WinGet](https://learn.microsoft.com/windows/package-manager/winget/install) · [Установщик CMake](https://cmake.org/download/)

```powershell
winget install --exact --id Kitware.CMake
```

## Запуск из PowerShell

Откройте в Проводнике корень клонированного или распакованного проекта, где находятся папки `src` и `tests`. В адресной строке Проводника введите `powershell` и нажмите Enter. Выполните команды ниже и по запросу укажите пути к инструментам своей установки. Папка комплекта Qt содержит `lib/cmake/Qt6/Qt6Config.cmake`, папка компилятора содержит `g++.exe`, а папка Ninja содержит `ninja.exe`.

```powershell
$qtKit = (Read-Host 'Папка комплекта Qt для MinGW').Trim().Trim('"')
$mingwBin = (Read-Host 'Папка с g++.exe').Trim().Trim('"')
$ninjaDir = (Read-Host 'Папка с ninja.exe').Trim().Trim('"')
$env:Path = "$mingwBin;$ninjaDir;$(Join-Path $qtKit 'bin');$env:Path"
$env:QT_QPA_FONTDIR = Join-Path $env:SystemRoot 'Fonts'
$buildDir = Join-Path (Get-Location) 'build/stage4-tests'
$compiler = Join-Path $mingwBin 'g++.exe'

cmake -S tests -B $buildDir -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$qtKit" "-DCMAKE_CXX_COMPILER=$compiler"
cmake --build $buildDir
ctest --test-dir $buildDir --output-on-failure --no-tests=error
```

Первая команда CMake настраивает проект тестов, вторая собирает его. CTest показывает результат каждой из трёх программ. Параметр `--output-on-failure` выводит доступный журнал для упавших программ. После изменения исходников повторите сборку и запуск. При смене комплекта Qt или компилятора задайте новый каталог в `$buildDir`. Переменные окружения из примера действуют в текущем окне PowerShell.

Чтобы запустить только проверки SQLite, используйте фильтр по имени программы. [Параметры CTest](https://cmake.org/cmake/help/latest/manual/ctest.1.html)

```powershell
ctest --test-dir $buildDir -R '^tst_storage$' -V
```

Чтобы проверить один сценарий, передайте тестовой программе имя функции из таблицы тест-кейсов. Например, следующий запуск проверяет создание, изменение и удаление подписки и записывает результат в текстовый журнал. [Параметры Qt Test](https://doc.qt.io/qt-6/qtest-overview.html#qt-test-command-line-arguments)

```powershell
$log = Join-Path $buildDir 'subscriptionLifecycle.txt'
& (Join-Path $buildDir 'tst_storage.exe') subscriptionLifecycle -o "$log,txt"
Get-Content -LiteralPath $log
```

## Запуск из Qt Creator

Откройте `tests/CMakeLists.txt` как отдельный проект, выберите комплект Qt 6 с соответствующим ему компилятором и соберите проект. Для запуска из PowerShell укажите в `ctest --test-dir` каталог сборки из настроек проекта. В `PATH` этого окна должны быть доступны `ctest`, папка `bin` выбранного комплекта Qt и библиотеки его компилятора.

## Результаты проверки

9 декабря 2026 года проект тестов собран в режиме Release на Windows с Qt 6.12.0 и MinGW 13.1.0.

| Набор | Тест-кейсы | Пройдено с учётом вариантов данных |
|---|---:|---:|
| Калькулятор | 6 | 14 |
| SQLite | 11 | 19 |
| Интерфейс | 6 | 6 |
| Всего | 23 | 39 |

CTest подтвердил прохождение всех трёх программ. Для каждого набора также прошла серия из трёх запусков с параметрами `--repeat until-fail:3 -j 3`. В таблицу входят сценарии и варианты данных, служебные действия настройки и очистки не учтены.
