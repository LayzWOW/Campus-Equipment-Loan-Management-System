# Campus Equipment Loan Management System

## 1. Load the database (MariaDB server running, inside sql/)
    sudo mysql < 01_setup_db.sql
    sudo mysql CampusLoanDB < 03_reports_2b.sql

`01` resets the database, so run it again for a fresh start.
`01` already creates the history table and trigger, so `02` stops with
"table already exists". To still run its test query:

    sudo mysql --force CampusLoanDB < 02_time_variant_1c.sql

(`--force` carries on past the errors.)

`04` adds loan L007, so run it once per fresh setup.
`05` is the two terminal locking demo: paste it step by step into two sessions.
Running it as a file only runs the Session 1 lines.

## 2. Run the app
    sudo ./bin/campus_loan_linux_x86_64

## 3. Or build it yourself (Ubuntu/Debian, needs internet the first time)
    sudo apt install g++ cmake git pkg-config libmariadb-dev libmariadb-dev-compat mariadb-server
    cmake -B build
    cmake --build build
    sudo ./build/campus_loan

The app connects to localhost as root with an empty password (see DbConfig in src/main.cpp).
