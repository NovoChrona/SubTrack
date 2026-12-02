cmake_minimum_required(VERSION 3.21)
project(SubTrack VERSION 0.1.0 LANGUAGES CXX)

find_package(Qt6 REQUIRED COMPONENTS Core Sql Widgets)

add_library(subtrack_database STATIC
    src/auth.cpp
    src/auth.h
    src/database.cpp
    src/database.h
    src/subscriptions.cpp
    src/subscriptions.h
)
target_compile_features(subtrack_database PUBLIC cxx_std_17)
target_link_libraries(subtrack_database PUBLIC Qt6::Sql PRIVATE bcrypt)

add_executable(subtrack_db_init src/db_init_main.cpp)
target_link_libraries(subtrack_db_init PRIVATE subtrack_database Qt6::Core)

add_library(subtrack_calculator STATIC src/expenses.cpp src/expenses.h)
target_compile_features(subtrack_calculator PUBLIC cxx_std_17)
target_link_libraries(subtrack_calculator PUBLIC Qt6::Core)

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

if(MSVC)
    target_compile_options(subtrack_database PRIVATE /utf-8)
    target_compile_options(subtrack PRIVATE /utf-8)
endif()
