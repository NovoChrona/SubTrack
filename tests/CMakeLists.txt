cmake_minimum_required(VERSION 3.21)
project(SubTrackTests LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 REQUIRED COMPONENTS Core Sql Widgets Test)
enable_testing()

if(MSVC)
    add_compile_options(/utf-8)
endif()

# Одна программа тестирует исходники приложения из отдельного проекта.
set(subtrack_src "${CMAKE_CURRENT_LIST_DIR}/../src")
add_executable(SubTrackTests
    subtrack_tests.cpp
    "${subtrack_src}/auth.cpp"
    "${subtrack_src}/database.cpp"
    "${subtrack_src}/expenses.cpp"
    "${subtrack_src}/notifications.cpp"
    "${subtrack_src}/subscriptions.cpp"
    "${subtrack_src}/ui/expenses_page.cpp"
    "${subtrack_src}/ui/main_window.cpp"
    "${subtrack_src}/ui/subscription_dialog.cpp"
    "${subtrack_src}/ui/widgets.cpp"
)
target_include_directories(SubTrackTests PRIVATE "${subtrack_src}")
target_link_libraries(SubTrackTests PRIVATE Qt6::Sql Qt6::Test Qt6::Widgets bcrypt)
set_target_properties(SubTrackTests PROPERTIES AUTOMOC ON)
add_test(NAME SubTrackTests COMMAND SubTrackTests -o -,txt)
set_tests_properties(SubTrackTests PROPERTIES TIMEOUT 60)

# Готовый комплект для Windows x64 собирается из Release-версии Qt для MinGW.
if(MINGW AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_SIZEOF_VOID_P EQUAL 8)
    get_target_property(qt_core_dll Qt6::Core IMPORTED_LOCATION_RELEASE)
    get_filename_component(qt_bin "${qt_core_dll}" DIRECTORY)
    get_filename_component(qt_plugins "${qt_bin}/../plugins" ABSOLUTE)

    install(TARGETS SubTrackTests RUNTIME DESTINATION . CONFIGURATIONS Release)
    install(FILES
        "$<TARGET_FILE:Qt6::Core>"
        "$<TARGET_FILE:Qt6::Gui>"
        "$<TARGET_FILE:Qt6::Widgets>"
        "$<TARGET_FILE:Qt6::Sql>"
        "$<TARGET_FILE:Qt6::Test>"
        "${qt_bin}/libgcc_s_seh-1.dll"
        "${qt_bin}/libstdc++-6.dll"
        "${qt_bin}/libwinpthread-1.dll"
        DESTINATION . CONFIGURATIONS Release)
    install(FILES "${qt_plugins}/platforms/qoffscreen.dll" DESTINATION platforms CONFIGURATIONS Release)
    install(FILES "${qt_plugins}/sqldrivers/qsqlite.dll" DESTINATION sqldrivers CONFIGURATIONS Release)

    # Qt ищет библиотеки плагинов рядом с тестовыми программами.
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/portable-qt.conf" "[Paths]\nPrefix = .\nPlugins = .\n")
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/portable-qt.conf"
        DESTINATION . RENAME qt.conf CONFIGURATIONS Release)
endif()
