# Campus Equipment Loan Management System

A relational database and Python CLI CRUD application for managing campus equipment loans, borrowers (students and staff), officers, equipment types, and equipment condition history.

## Repository Structure

- `sql/setup_db.sql` — MariaDB/MySQL schema (`CampusLoanDB`), `trg_equipment_condition_hist` trigger, and sample seed data.
- `CMakeLists.txt` — CMake build configuration (fetches FTXUI `v5.0.0` and links `libmariadb`).
- `src/main.cpp` — C++20 FTXUI TUI application.
- `src/loan_tui.py` — Built-in `curses` TUI application (Python).
- `src/loan_crud_cli.py` — Interactive command-line CRUD application (Python).
- `requirements.txt` — Python dependencies (`mysql-connector-python`, `textual`).

## Database Schema (3NF)

- `BORROWER` (`BorrowerID`, `BorrowerName`, `BorrowerEmail`, `BorrowerPhone`, `BorrowerType`)
  - `STUDENT` (`BorrowerID`, `Programme`, `StudyYear`)
  - `STAFF` (`BorrowerID`, `Department`, `OfficeExtension`)
- `OFFICER` (`OfficerID`, `OfficerName`, `OfficerEmail`)
- `EQUIPMENT_TYPE` (`TypeID`, `TypeName`, `StandardLoanDays`)
- `EQUIPMENT` (`EquipmentID`, `SerialNumber`, `Model`, `ConditionStatus`, `AvailabilityStatus`, `TypeID`)
- `Equipment_Hist` (`HistID`, `EquipmentID`, `OldConditionStatus`, `ChangedAt`) — populated automatically by `trg_equipment_condition_hist` on `ConditionStatus` updates.
- `LOAN` (`LoanID`, `LoanDate`, `BorrowerID`, `OfficerID`)
- `LOAN_ITEM` (`LoanID`, `EquipmentID`, `DueDate`, `ReturnDate`, `ReturnCondition`)

## Setup & Usage

1. **Initialize the database** (MariaDB / MySQL):
   ```bash
   mysql -u root -p < sql/setup_db.sql
   ```

2. **Build and run the C++ FTXUI application**:
   ```bash
   sudo apt install libmariadb-dev cmake g++
   cmake -B build
   cmake --build build -j
   ./build/campus_loan_tui
   ```
