import curses
from mysql.connector import Error

from loan_crud_cli import get_conn


def init_colors():
    curses.start_color()
    curses.use_default_colors()
    curses.init_pair(1, curses.COLOR_BLACK, curses.COLOR_CYAN)   # Highlighted item
    curses.init_pair(2, curses.COLOR_CYAN, -1)                   # Header / title
    curses.init_pair(3, curses.COLOR_GREEN, -1)                  # Success
    curses.init_pair(4, curses.COLOR_RED, -1)                    # Error
    curses.init_pair(5, curses.COLOR_YELLOW, -1)                 # Hint / status


def draw_header(stdscr, title, subtitle=""):
    h, w = stdscr.getmaxyx()
    stdscr.attron(curses.color_pair(2) | curses.A_BOLD)
    stdscr.addnstr(0, 2, title, w - 4)
    stdscr.attroff(curses.color_pair(2) | curses.A_BOLD)
    if subtitle:
        stdscr.addnstr(1, 2, subtitle, w - 4)
    stdscr.hline(2, 1, curses.ACS_HLINE, max(1, w - 2))


def show_message(stdscr, msg, is_error=False):
    h, w = stdscr.getmaxyx()
    pair = curses.color_pair(4) if is_error else curses.color_pair(3)
    stdscr.clear()
    draw_header(stdscr, "Status")
    stdscr.attron(pair | curses.A_BOLD)
    stdscr.addnstr(4, 2, msg, w - 4)
    stdscr.attroff(pair | curses.A_BOLD)
    stdscr.attron(curses.color_pair(5))
    stdscr.addnstr(h - 2, 2, "Press any key to continue...", w - 4)
    stdscr.attroff(curses.color_pair(5))
    stdscr.refresh()
    stdscr.getch()


def prompt_input(stdscr, title, fields):
    """Prompt the user for a list of (label, default) fields. Returns dict or None if cancelled."""
    curses.echo()
    curses.curs_set(1)
    values = {}
    try:
        stdscr.clear()
        h, w = stdscr.getmaxyx()
        draw_header(stdscr, title, "Enter values (leave blank to cancel on first field)")
        row = 4
        for idx, label in enumerate(fields):
            if row >= h - 3:
                break
            stdscr.addnstr(row, 2, f"{label}: ", w - 4)
            stdscr.refresh()
            raw = stdscr.getstr(row, min(w - 2, len(label) + 4), 120)
            val = raw.decode("utf-8", errors="replace").strip()
            if idx == 0 and not val:
                return None
            values[label] = val
            row += 2
        return values
    finally:
        curses.noecho()
        curses.curs_set(0)


def show_table(stdscr, title, sql, params=()):
    try:
        with get_conn() as conn:
            with conn.cursor() as cur:
                cur.execute(sql, params)
                rows = cur.fetchall()
                headers = [col[0] for col in cur.description]
    except Error as e:
        show_message(stdscr, f"[ERROR] {e.msg}", is_error=True)
        return

    if not rows:
        show_message(stdscr, f"{title}: (no records)")
        return

    widths = [max(len(str(h)), *(len(str(r[i])) for r in rows)) for i, h in enumerate(headers)]
    fmt = " | ".join(f"{{:<{w}}}" for w in widths)
    lines = [
        fmt.format(*headers),
        "-+-".join("-" * w for w in widths),
        *(fmt.format(*(str(x) if x is not None else "NULL" for x in r)) for r in rows),
    ]

    offset = 0
    while True:
        stdscr.clear()
        h, w = stdscr.getmaxyx()
        draw_header(stdscr, f"{title} ({len(rows)} rows)", "UP/DOWN to scroll | q or ESC to go back")
        visible = max(1, h - 5)
        for i in range(visible):
            idx = offset + i
            if idx >= len(lines):
                break
            if idx < 2:
                stdscr.attron(curses.A_BOLD)
            stdscr.addnstr(3 + i, 2, lines[idx], w - 4)
            if idx < 2:
                stdscr.attroff(curses.A_BOLD)
        stdscr.refresh()

        key = stdscr.getch()
        if key in (ord("q"), ord("Q"), 27):
            break
        elif key == curses.KEY_DOWN and offset + visible < len(lines):
            offset += 1
        elif key == curses.KEY_UP and offset > 0:
            offset -= 1
        elif key == curses.KEY_NPAGE:
            offset = min(max(0, len(lines) - visible), offset + visible)
        elif key == curses.KEY_PPAGE:
            offset = max(0, offset - visible)


def run_write_tui(stdscr, sql, params=(), success_msg="Operation succeeded."):
    try:
        with get_conn() as conn:
            with conn.cursor() as cur:
                cur.execute(sql, params)
                conn.commit()
                show_message(stdscr, f"[OK] {success_msg} (affected rows: {cur.rowcount})")
    except Error as e:
        show_message(stdscr, f"[BLOCKED / ERROR] {e.msg} (code {e.errno})", is_error=True)


def menu_select(stdscr, title, options):
    """Display a navigable menu. Returns selected index or -1 on ESC/q."""
    idx = 0
    while True:
        stdscr.clear()
        h, w = stdscr.getmaxyx()
        draw_header(stdscr, title, "Use UP/DOWN + ENTER to select | q or ESC to go back")
        for i, label in enumerate(options):
            y = 4 + i
            if y >= h - 2:
                break
            if i == idx:
                stdscr.attron(curses.color_pair(1) | curses.A_BOLD)
                stdscr.addnstr(y, 4, f" > {label} ", w - 6)
                stdscr.attroff(curses.color_pair(1) | curses.A_BOLD)
            else:
                stdscr.addnstr(y, 4, f"   {label} ", w - 6)
        stdscr.refresh()

        key = stdscr.getch()
        if key == curses.KEY_UP:
            idx = (idx - 1) % len(options)
        elif key == curses.KEY_DOWN:
            idx = (idx + 1) % len(options)
        elif key in (10, 13, curses.KEY_ENTER):
            return idx
        elif key in (ord("q"), ord("Q"), 27):
            return -1


def borrower_menu(stdscr):
    options = ["List Borrowers", "Add Borrower", "Update Borrower", "Delete Borrower", "Back"]
    while True:
        ch = menu_select(stdscr, "Borrowers (Student / Staff)", options)
        if ch in (-1, 4):
            break
        elif ch == 0:
            show_table(
                stdscr,
                "Borrowers",
                """
                SELECT b.BorrowerID, b.BorrowerName, b.BorrowerEmail, b.BorrowerPhone,
                       b.BorrowerType, s.Programme, s.StudyYear, st.Department, st.OfficeExtension
                FROM BORROWER b
                LEFT JOIN STUDENT s ON b.BorrowerID = s.BorrowerID
                LEFT JOIN STAFF st ON b.BorrowerID = st.BorrowerID
                ORDER BY b.BorrowerID
                """,
            )
        elif ch == 1:
            data = prompt_input(stdscr, "Add Borrower", ["BorrowerID", "Name", "Email", "Phone", "Type (Student/Staff)"])
            if not data:
                continue
            btype = data["Type (Student/Staff)"].capitalize()
            if btype not in ("Student", "Staff"):
                show_message(stdscr, "[ERROR] BorrowerType must be Student or Staff.", is_error=True)
                continue
            sub = prompt_input(
                stdscr,
                f"Add {btype} Details",
                ["Programme", "StudyYear"] if btype == "Student" else ["Department", "OfficeExtension"],
            )
            if not sub:
                continue
            try:
                with get_conn() as conn:
                    with conn.cursor() as cur:
                        cur.execute(
                            "INSERT INTO BORROWER VALUES (%s, %s, %s, %s, %s)",
                            (data["BorrowerID"], data["Name"], data["Email"], data["Phone"], btype),
                        )
                        if btype == "Student":
                            cur.execute(
                                "INSERT INTO STUDENT VALUES (%s, %s, %s)",
                                (data["BorrowerID"], sub["Programme"], int(sub["StudyYear"])),
                            )
                        else:
                            cur.execute(
                                "INSERT INTO STAFF VALUES (%s, %s, %s)",
                                (data["BorrowerID"], sub["Department"], sub["OfficeExtension"]),
                            )
                        conn.commit()
                        show_message(stdscr, f"[OK] Added {btype} borrower {data['BorrowerID']}.")
            except (Error, ValueError) as e:
                show_message(stdscr, f"[ERROR] {getattr(e, 'msg', str(e))}", is_error=True)
        elif ch == 2:
            data = prompt_input(stdscr, "Update Borrower", ["BorrowerID", "New Phone", "New Email"])
            if data:
                run_write_tui(
                    stdscr,
                    "UPDATE BORROWER SET BorrowerPhone=%s, BorrowerEmail=%s WHERE BorrowerID=%s",
                    (data["New Phone"], data["New Email"], data["BorrowerID"]),
                    f"Updated borrower {data['BorrowerID']}.",
                )
        elif ch == 3:
            data = prompt_input(stdscr, "Delete Borrower", ["BorrowerID"])
            if data:
                run_write_tui(
                    stdscr,
                    "DELETE FROM BORROWER WHERE BorrowerID=%s",
                    (data["BorrowerID"],),
                    f"Deleted borrower {data['BorrowerID']}.",
                )


def equipment_menu(stdscr):
    options = ["List Equipment", "Add Equipment", "Update Equipment", "Delete Equipment", "View Condition History", "Back"]
    while True:
        ch = menu_select(stdscr, "Equipment Items", options)
        if ch in (-1, 5):
            break
        elif ch == 0:
            show_table(
                stdscr,
                "Equipment Items",
                """
                SELECT e.EquipmentID, e.SerialNumber, e.Model, e.ConditionStatus,
                       e.AvailabilityStatus, e.TypeID, t.TypeName
                FROM EQUIPMENT e
                JOIN EQUIPMENT_TYPE t ON e.TypeID = t.TypeID
                ORDER BY e.EquipmentID
                """,
            )
        elif ch == 1:
            data = prompt_input(
                stdscr,
                "Add Equipment",
                ["EquipmentID", "SerialNumber", "Model", "ConditionStatus", "AvailabilityStatus (Available/On Loan)", "TypeID"],
            )
            if data:
                run_write_tui(
                    stdscr,
                    "INSERT INTO EQUIPMENT (EquipmentID, SerialNumber, Model, ConditionStatus, AvailabilityStatus, TypeID) VALUES (%s, %s, %s, %s, %s, %s)",
                    (
                        data["EquipmentID"],
                        data["SerialNumber"],
                        data["Model"],
                        data["ConditionStatus"],
                        data["AvailabilityStatus (Available/On Loan)"],
                        data["TypeID"],
                    ),
                    f"Added equipment {data['EquipmentID']}.",
                )
        elif ch == 2:
            data = prompt_input(
                stdscr,
                "Update Equipment",
                ["EquipmentID", "New ConditionStatus", "New AvailabilityStatus (Available/On Loan)"],
            )
            if data:
                run_write_tui(
                    stdscr,
                    "UPDATE EQUIPMENT SET ConditionStatus=%s, AvailabilityStatus=%s WHERE EquipmentID=%s",
                    (
                        data["New ConditionStatus"],
                        data["New AvailabilityStatus (Available/On Loan)"],
                        data["EquipmentID"],
                    ),
                    f"Updated equipment {data['EquipmentID']}.",
                )
        elif ch == 3:
            data = prompt_input(stdscr, "Delete Equipment", ["EquipmentID"])
            if data:
                run_write_tui(
                    stdscr,
                    "DELETE FROM EQUIPMENT WHERE EquipmentID=%s",
                    (data["EquipmentID"],),
                    f"Deleted equipment {data['EquipmentID']}.",
                )
        elif ch == 4:
            show_table(stdscr, "Equipment Condition History", "SELECT * FROM Equipment_Hist ORDER BY HistID DESC")


def officer_menu(stdscr):
    options = ["List Officers", "Add Officer", "Update Officer", "Delete Officer", "Back"]
    while True:
        ch = menu_select(stdscr, "Officers", options)
        if ch in (-1, 4):
            break
        elif ch == 0:
            show_table(stdscr, "Officers", "SELECT * FROM OFFICER ORDER BY OfficerID")
        elif ch == 1:
            data = prompt_input(stdscr, "Add Officer", ["OfficerID", "OfficerName", "OfficerEmail"])
            if data:
                run_write_tui(
                    stdscr,
                    "INSERT INTO OFFICER VALUES (%s, %s, %s)",
                    (data["OfficerID"], data["OfficerName"], data["OfficerEmail"]),
                    f"Added officer {data['OfficerID']}.",
                )
        elif ch == 2:
            data = prompt_input(stdscr, "Update Officer", ["OfficerID", "New OfficerName", "New OfficerEmail"])
            if data:
                run_write_tui(
                    stdscr,
                    "UPDATE OFFICER SET OfficerName=%s, OfficerEmail=%s WHERE OfficerID=%s",
                    (data["New OfficerName"], data["New OfficerEmail"], data["OfficerID"]),
                    f"Updated officer {data['OfficerID']}.",
                )
        elif ch == 3:
            data = prompt_input(stdscr, "Delete Officer", ["OfficerID"])
            if data:
                run_write_tui(
                    stdscr,
                    "DELETE FROM OFFICER WHERE OfficerID=%s",
                    (data["OfficerID"],),
                    f"Deleted officer {data['OfficerID']}.",
                )


def equipment_type_menu(stdscr):
    options = ["List Equipment Types", "Add Equipment Type", "Update Equipment Type", "Delete Equipment Type", "Back"]
    while True:
        ch = menu_select(stdscr, "Equipment Types", options)
        if ch in (-1, 4):
            break
        elif ch == 0:
            show_table(stdscr, "Equipment Types", "SELECT * FROM EQUIPMENT_TYPE ORDER BY TypeID")
        elif ch == 1:
            data = prompt_input(stdscr, "Add Equipment Type", ["TypeID", "TypeName", "StandardLoanDays"])
            if data:
                try:
                    days = int(data["StandardLoanDays"])
                except ValueError:
                    show_message(stdscr, "[ERROR] StandardLoanDays must be an integer.", is_error=True)
                    continue
                run_write_tui(
                    stdscr,
                    "INSERT INTO EQUIPMENT_TYPE VALUES (%s, %s, %s)",
                    (data["TypeID"], data["TypeName"], days),
                    f"Added equipment type {data['TypeID']}.",
                )
        elif ch == 2:
            data = prompt_input(stdscr, "Update Equipment Type", ["TypeID", "New TypeName", "New StandardLoanDays"])
            if data:
                try:
                    days = int(data["New StandardLoanDays"])
                except ValueError:
                    show_message(stdscr, "[ERROR] StandardLoanDays must be an integer.", is_error=True)
                    continue
                run_write_tui(
                    stdscr,
                    "UPDATE EQUIPMENT_TYPE SET TypeName=%s, StandardLoanDays=%s WHERE TypeID=%s",
                    (data["New TypeName"], days, data["TypeID"]),
                    f"Updated equipment type {data['TypeID']}.",
                )
        elif ch == 3:
            data = prompt_input(stdscr, "Delete Equipment Type", ["TypeID"])
            if data:
                run_write_tui(
                    stdscr,
                    "DELETE FROM EQUIPMENT_TYPE WHERE TypeID=%s",
                    (data["TypeID"],),
                    f"Deleted equipment type {data['TypeID']}.",
                )


def loan_menu(stdscr):
    options = [
        "List Loans & Items",
        "Create Loan + Item",
        "Update Loan Header",
        "Record Item Return",
        "Delete Loan Item",
        "Delete Loan",
        "Back",
    ]
    while True:
        ch = menu_select(stdscr, "Loans & Loan Items", options)
        if ch in (-1, 6):
            break
        elif ch == 0:
            show_table(
                stdscr,
                "Loans and Loan Items",
                """
                SELECT l.LoanID, l.LoanDate, b.BorrowerName, o.OfficerName,
                       li.EquipmentID, li.DueDate, li.ReturnDate, li.ReturnCondition
                FROM LOAN l
                JOIN BORROWER b ON l.BorrowerID = b.BorrowerID
                JOIN OFFICER o ON l.OfficerID = o.OfficerID
                LEFT JOIN LOAN_ITEM li ON l.LoanID = li.LoanID
                ORDER BY l.LoanID, li.EquipmentID
                """,
            )
        elif ch == 1:
            data = prompt_input(
                stdscr,
                "Create Loan + Item",
                ["LoanID", "LoanDate (YYYY-MM-DD)", "BorrowerID", "OfficerID", "EquipmentID", "DueDate (YYYY-MM-DD)"],
            )
            if data:
                try:
                    with get_conn() as conn:
                        with conn.cursor() as cur:
                            cur.execute("START TRANSACTION")
                            cur.execute(
                                "INSERT INTO LOAN VALUES (%s, %s, %s, %s)",
                                (data["LoanID"], data["LoanDate (YYYY-MM-DD)"], data["BorrowerID"], data["OfficerID"]),
                            )
                            cur.execute(
                                "INSERT INTO LOAN_ITEM (LoanID, EquipmentID, DueDate) VALUES (%s, %s, %s)",
                                (data["LoanID"], data["EquipmentID"], data["DueDate (YYYY-MM-DD)"]),
                            )
                            cur.execute(
                                "UPDATE EQUIPMENT SET AvailabilityStatus='On Loan' WHERE EquipmentID=%s",
                                (data["EquipmentID"],),
                            )
                            conn.commit()
                            show_message(stdscr, f"[OK] Created loan {data['LoanID']} with item {data['EquipmentID']}.")
                except Error as e:
                    show_message(stdscr, f"[ERROR] {e.msg}", is_error=True)
        elif ch == 2:
            data = prompt_input(stdscr, "Update Loan Header", ["LoanID", "New LoanDate (YYYY-MM-DD)", "New OfficerID"])
            if data:
                run_write_tui(
                    stdscr,
                    "UPDATE LOAN SET LoanDate=%s, OfficerID=%s WHERE LoanID=%s",
                    (data["New LoanDate (YYYY-MM-DD)"], data["New OfficerID"], data["LoanID"]),
                    f"Updated loan {data['LoanID']}.",
                )
        elif ch == 3:
            data = prompt_input(
                stdscr,
                "Record Item Return",
                ["LoanID", "EquipmentID", "ReturnDate (YYYY-MM-DD)", "ReturnCondition"],
            )
            if data:
                try:
                    with get_conn() as conn:
                        with conn.cursor() as cur:
                            cur.execute("START TRANSACTION")
                            cur.execute(
                                "UPDATE LOAN_ITEM SET ReturnDate=%s, ReturnCondition=%s WHERE LoanID=%s AND EquipmentID=%s",
                                (data["ReturnDate (YYYY-MM-DD)"], data["ReturnCondition"], data["LoanID"], data["EquipmentID"]),
                            )
                            cur.execute(
                                "UPDATE EQUIPMENT SET ConditionStatus=%s, AvailabilityStatus='Available' WHERE EquipmentID=%s",
                                (data["ReturnCondition"], data["EquipmentID"]),
                            )
                            conn.commit()
                            show_message(stdscr, f"[OK] Recorded return for {data['EquipmentID']} on loan {data['LoanID']}.")
                except Error as e:
                    show_message(stdscr, f"[ERROR] {e.msg}", is_error=True)
        elif ch == 4:
            data = prompt_input(stdscr, "Delete Loan Item", ["LoanID", "EquipmentID"])
            if data:
                run_write_tui(
                    stdscr,
                    "DELETE FROM LOAN_ITEM WHERE LoanID=%s AND EquipmentID=%s",
                    (data["LoanID"], data["EquipmentID"]),
                    f"Deleted item {data['EquipmentID']} from loan {data['LoanID']}.",
                )
        elif ch == 5:
            data = prompt_input(stdscr, "Delete Loan", ["LoanID"])
            if data:
                run_write_tui(
                    stdscr,
                    "DELETE FROM LOAN WHERE LoanID=%s",
                    (data["LoanID"],),
                    f"Deleted loan {data['LoanID']}.",
                )


def main(stdscr):
    curses.curs_set(0)
    init_colors()
    options = [
        "Borrowers (Student / Staff)",
        "Equipment Items",
        "Officers",
        "Loans & Loan Items",
        "Equipment Types",
        "Exit",
    ]
    while True:
        ch = menu_select(stdscr, "Campus Equipment Loan Management System (TUI)", options)
        if ch in (-1, 5):
            break
        elif ch == 0:
            borrower_menu(stdscr)
        elif ch == 1:
            equipment_menu(stdscr)
        elif ch == 2:
            officer_menu(stdscr)
        elif ch == 3:
            loan_menu(stdscr)
        elif ch == 4:
            equipment_type_menu(stdscr)


if __name__ == "__main__":
    curses.wrapper(main)
