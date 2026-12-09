# Минимальная версия CMake и параметры проекта на C++.
cmake_minimum_required(VERSION 3.21)
project(SubTrack VERSION 0.1.0 LANGUAGES CXX)

# Core нужен для базовых типов Qt, Sql для SQLite, Widgets для графического интерфейса.
find_package(Qt6 REQUIRED COMPONENTS Core Sql Widgets)

# Общая библиотека для настройки базы, аккаунтов и хранения подписок.
add_library(subtrack_database STATIC
    src/auth.cpp
    src/auth.h
    src/database.cpp
    src/database.h
    src/subscriptions.cpp
    src/subscriptions.h
)
target_compile_features(subtrack_database PUBLIC cxx_std_17)
# Qt SQL нужен клиентам библиотеки, bcrypt используется внутри авторизации через Windows CNG.
target_link_libraries(subtrack_database PUBLIC Qt6::Sql PRIVATE bcrypt)

# Консольная утилита создаёт базу или выводит строки таблицы.
add_executable(subtrack_db_init src/db_init_main.cpp)
target_link_libraries(subtrack_db_init PRIVATE subtrack_database Qt6::Core)

# Калькулятор принимает данные о подписках и использует только Qt Core.
add_library(subtrack_calculator STATIC src/expenses.cpp src/expenses.h)
target_compile_features(subtrack_calculator PUBLIC cxx_std_17)
target_link_libraries(subtrack_calculator PUBLIC Qt6::Core)

# Оконное приложение объединяет интерфейс, хранилище, калькулятор и уведомления.
add_executable(subtrack WIN32
    src/main.cpp
    src/notifications.cpp
    src/notifications.h
    src/ui/expenses_page.cpp
    src/ui/expenses_page.h
    src/ui/main_window.cpp
    src/ui/main_window.h
    src/ui/subscription_dialog.cpp
    src/ui/subscription_dialog.h
    src/ui/widgets.cpp
    src/ui/widgets.h
)
target_link_libraries(subtrack PRIVATE subtrack_database subtrack_calculator Qt6::Widgets)

# При сборке MSVC явно задаём UTF-8 для исходников с русскими строками.
if(MSVC)
    target_compile_options(subtrack_database PRIVATE /utf-8)
    target_compile_options(subtrack PRIVATE /utf-8)
endif()
