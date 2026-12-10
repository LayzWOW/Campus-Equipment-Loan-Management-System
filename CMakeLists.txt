cmake_minimum_required(VERSION 3.16)
project(CampusLoanTUI LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

FetchContent_Declare(
    ftxui
    GIT_REPOSITORY https://github.com/ArthurSonzogni/FTXUI
    GIT_TAG v5.0.0
)
FetchContent_MakeAvailable(ftxui)

find_path(MARIADB_INCLUDE_DIR mysql.h
    PATH_SUFFIXES mariadb mysql
)
find_library(MARIADB_LIBRARY
    NAMES mariadb mariadbclient mysqlclient
)

if(NOT MARIADB_INCLUDE_DIR OR NOT MARIADB_LIBRARY)
    message(FATAL_ERROR "MariaDB/MySQL C client library not found. Install libmariadb-dev (e.g. sudo apt install libmariadb-dev).")
endif()

add_executable(campus_loan_tui src/main.cpp)
target_include_directories(campus_loan_tui PRIVATE ${MARIADB_INCLUDE_DIR})
target_link_libraries(campus_loan_tui
    PRIVATE
        ftxui::screen
        ftxui::dom
        ftxui::component
        ${MARIADB_LIBRARY}
)
