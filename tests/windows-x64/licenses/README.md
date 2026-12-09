# Библиотеки комплекта SubTrackTests для Windows x64

Тестовая программа динамически загружает Qt Base 6.12.0. В комплект входят Qt Core, Gui, Widgets, Sql и Test, а также плагины `qoffscreen.dll` и `qsqlite.dll`. Qt является работой The Qt Company Ltd. и других участников проекта. Комплект распространяет эти библиотеки на условиях LGPL версии 3. Их файлы можно заменить в папке программы на совместимые версии. [Исходники Qt Base 6.12.0](https://download.qt.io/archive/qt/6.12/6.12.0/submodules/qtbase-everywhere-src-6.12.0.tar.xz.mirrorlist) · [Условия лицензирования Qt](https://doc.qt.io/qt-6/licensing.html)

В файле [qtbase-6.12.0.spdx](qtbase-6.12.0.spdx) приведены сведения производителя о составе сборки Qt Base и лицензиях её компонентов. В комплект также входят [тексты GPL 3](GPL-3.0.txt) и [LGPL 3](LGPL-3.0.txt).

Библиотеки `libgcc_s_seh-1.dll` и `libstdc++-6.dll` поставляются с комплектом Qt для MinGW и используют GPL 3 с [исключением для библиотек времени выполнения GCC](GCC-Runtime-Library-Exception.txt). `libwinpthread-1.dll` распространяется на условиях [лицензии winpthreads](winpthreads.txt). [Исходники GCC](https://gcc.gnu.org/releases.html) · [Исходники MinGW-w64](https://github.com/mingw-w64/mingw-w64/tree/master/mingw-w64-libraries/winpthreads)
