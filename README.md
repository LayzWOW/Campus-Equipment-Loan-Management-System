# Campus Equipment Loan Management System

A relational database and Python CLI CRUD application for managing campus equipment loans, borrowers (students and staff), officers, equipment types, and equipment condition history.

## Repository Structure

- `sql/setup_db.sql` — MariaDB/MySQL schema (`CampusLoanDB`), `trg_equipment_condition_hist` trigger, and sample seed data.
- `src/loan_tui.py` — Built-in `curses` TUI application (no extra TUI dependencies).
- `src/loan_crud_cli.py` — Interactive command-line CRUD application.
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

2. **Install Python dependencies**:
   ```bash
   pip install -r requirements.txt
   ```

3. **Configure database credentials** in `src/loan_crud_cli.py` (`DB_CONFIG`) if your MySQL/MariaDB user or password differs from `root` with an empty password.

4. **Run the TUI or CLI application**:
   ```bash
   python3 src/loan_tui.py
   ```
   *(Or use the plain CLI: `python3 src/loan_crud_cli.py`)*
