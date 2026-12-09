cmake_minimum_required(VERSION 3.21)
project(SubTrackTests LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 REQUIRED COMPONENTS Core Sql Widgets Test)
enable_testing()

if(MSVC)
    add_compile_options(/utf-8)
endif()

# Собираем исходники приложения, необходимые тестам.
set(subtrack_src "${CMAKE_CURRENT_LIST_DIR}/../src")
add_library(test_calculator STATIC "${subtrack_src}/expenses.cpp")
target_include_directories(test_calculator PUBLIC "${subtrack_src}")
target_link_libraries(test_calculator PUBLIC Qt6::Core)

add_library(test_storage STATIC
    "${subtrack_src}/auth.cpp"
    "${subtrack_src}/database.cpp"
    "${subtrack_src}/notifications.cpp"
    "${subtrack_src}/subscriptions.cpp"
)
target_include_directories(test_storage PUBLIC "${subtrack_src}")
target_link_libraries(test_storage PUBLIC Qt6::Sql PRIVATE bcrypt)

add_executable(tst_expenses tst_expenses.cpp)
target_link_libraries(tst_expenses PRIVATE test_calculator)

add_executable(tst_storage tst_storage.cpp)
target_link_libraries(tst_storage PRIVATE test_storage)

add_executable(tst_ui
    tst_ui.cpp
    "${subtrack_src}/ui/expenses_page.cpp"
    "${subtrack_src}/ui/main_window.cpp"
    "${subtrack_src}/ui/subscription_dialog.cpp"
    "${subtrack_src}/ui/widgets.cpp"
)
target_link_libraries(tst_ui PRIVATE test_storage test_calculator Qt6::Widgets)

foreach(suite IN ITEMS tst_expenses tst_storage tst_ui)
    set_target_properties(${suite} PROPERTIES AUTOMOC ON)
    target_link_libraries(${suite} PRIVATE Qt6::Test)
    add_test(NAME ${suite} COMMAND ${suite})
    set_tests_properties(${suite} PROPERTIES TIMEOUT 60)
endforeach()

# Qt Widgets обрабатывает события в памяти при запуске тестов из консоли.
set_tests_properties(tst_ui PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
