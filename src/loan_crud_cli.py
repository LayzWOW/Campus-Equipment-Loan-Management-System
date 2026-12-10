import mysql.connector
from mysql.connector import Error

DB_CONFIG = {
    "host": "localhost",
    "user": "root",
    "password": "",
    "database": "CampusLoanDB",
}


def get_conn():
    return mysql.connector.connect(**DB_CONFIG)


def print_rows(cursor, title):
    rows = cursor.fetchall()
    headers = [col[0] for col in cursor.description]
    print(f"\n--- {title} ({len(rows)} rows) ---")
    if not rows:
        print("(no records)")
        return
    widths = [max(len(str(h)), *(len(str(r[i])) for r in rows)) for i, h in enumerate(headers)]
    fmt = " | ".join(f"{{:<{w}}}" for w in widths)
    print(fmt.format(*headers))
    print("-+-".join("-" * w for w in widths))
    for r in rows:
        print(fmt.format(*(str(x) if x is not None else "NULL" for x in r)))


def run_select(sql, params=(), title="Result"):
    with get_conn() as conn:
        with conn.cursor() as cur:
            cur.execute(sql, params)
            print_rows(cur, title)


def run_write(sql, params=(), success_msg="Operation succeeded."):
    try:
        with get_conn() as conn:
            with conn.cursor() as cur:
                cur.execute(sql, params)
                conn.commit()
                print(f"[OK] {success_msg} (affected rows: {cur.rowcount})")
    except Error as e:
        print(f"[BLOCKED / ERROR] {e.msg} (code {e.errno})")


# ---------------- BORROWERS (Student / Staff) ----------------
def borrower_menu():
    while True:
        print("\n[Borrowers] 1:List  2:Add  3:Update  4:Delete  0:Back")
        ch = input("Choice: ").strip()
        if ch == "1":
            run_select(
                """
                SELECT b.BorrowerID, b.BorrowerName, b.BorrowerEmail, b.BorrowerPhone,
                       b.BorrowerType, s.Programme, s.StudyYear, st.Department, st.OfficeExtension
                FROM BORROWER b
                LEFT JOIN STUDENT s ON b.BorrowerID = s.BorrowerID
                LEFT JOIN STAFF st ON b.BorrowerID = st.BorrowerID
                ORDER BY b.BorrowerID
                """,
                title="Borrowers",
            )
        elif ch == "2":
            bid = input("BorrowerID: ").strip()
            name = input("Name: ").strip()
            email = input("Email: ").strip()
            phone = input("Phone: ").strip()
            btype = input("Type (Student/Staff): ").strip().capitalize()
            if btype not in ("Student", "Staff"):
                print("[ERROR] BorrowerType must be Student or Staff.")
                continue
            try:
                with get_conn() as conn:
                    with conn.cursor() as cur:
                        cur.execute(
                            "INSERT INTO BORROWER VALUES (%s, %s, %s, %s, %s)",
                            (bid, name, email, phone, btype),
                        )
                        if btype == "Student":
                            prog = input("Programme: ").strip()
                            yr = int(input("StudyYear: ").strip())
                            cur.execute("INSERT INTO STUDENT VALUES (%s, %s, %s)", (bid, prog, yr))
                        else:
                            dept = input("Department: ").strip()
                            ext = input("OfficeExtension: ").strip()
                            cur.execute("INSERT INTO STAFF VALUES (%s, %s, %s)", (bid, dept, ext))
                        conn.commit()
                        print(f"[OK] Added {btype} borrower {bid}.")
            except Error as e:
                print(f"[ERROR] {e.msg}")
        elif ch == "3":
            bid = input("BorrowerID to update: ").strip()
            phone = input("New Phone: ").strip()
            email = input("New Email: ").strip()
            run_write(
                "UPDATE BORROWER SET BorrowerPhone=%s, BorrowerEmail=%s WHERE BorrowerID=%s",
                (phone, email, bid),
                f"Updated borrower {bid}.",
            )
        elif ch == "4":
            bid = input("BorrowerID to delete: ").strip()
            run_write(
                "DELETE FROM BORROWER WHERE BorrowerID=%s",
                (bid,),
                f"Deleted borrower {bid}.",
            )
        elif ch == "0":
            break


# ---------------- EQUIPMENT ITEMS ----------------
def equipment_menu():
    while True:
        print("\n[Equipment] 1:List  2:Add  3:Update  4:Delete  5:View History  0:Back")
        ch = input("Choice: ").strip()
        if ch == "1":
            run_select(
                """
                SELECT e.EquipmentID, e.SerialNumber, e.Model, e.ConditionStatus,
                       e.AvailabilityStatus, e.TypeID, t.TypeName
                FROM EQUIPMENT e
                JOIN EQUIPMENT_TYPE t ON e.TypeID = t.TypeID
                ORDER BY e.EquipmentID
                """,
                title="Equipment Items",
            )
        elif ch == "2":
            eid = input("EquipmentID: ").strip()
            sn = input("SerialNumber: ").strip()
            model = input("Model: ").strip()
            cond = input("ConditionStatus: ").strip()
            avail = input("AvailabilityStatus (Available/On Loan): ").strip()
            tid = input("TypeID: ").strip()
            run_write(
                "INSERT INTO EQUIPMENT (EquipmentID, SerialNumber, Model, ConditionStatus, AvailabilityStatus, TypeID) VALUES (%s, %s, %s, %s, %s, %s)",
                (eid, sn, model, cond, avail, tid),
                f"Added equipment {eid}.",
            )
        elif ch == "3":
            eid = input("EquipmentID to update: ").strip()
            cond = input("New ConditionStatus: ").strip()
            avail = input("New AvailabilityStatus (Available/On Loan): ").strip()
            run_write(
                "UPDATE EQUIPMENT SET ConditionStatus=%s, AvailabilityStatus=%s WHERE EquipmentID=%s",
                (cond, avail, eid),
                f"Updated equipment {eid}.",
            )
        elif ch == "4":
            eid = input("EquipmentID to delete: ").strip()
            run_write(
                "DELETE FROM EQUIPMENT WHERE EquipmentID=%s",
                (eid,),
                f"Deleted equipment {eid}.",
            )
        elif ch == "5":
            run_select("SELECT * FROM Equipment_Hist ORDER BY HistID DESC", title="Equipment Condition History")
        elif ch == "0":
            break


# ---------------- OFFICERS ----------------
def officer_menu():
    while True:
        print("\n[Officers] 1:List  2:Add  3:Update  4:Delete  0:Back")
        ch = input("Choice: ").strip()
        if ch == "1":
            run_select("SELECT * FROM OFFICER ORDER BY OfficerID", title="Officers")
        elif ch == "2":
            oid = input("OfficerID: ").strip()
            name = input("OfficerName: ").strip()
            email = input("OfficerEmail: ").strip()
            run_write(
                "INSERT INTO OFFICER VALUES (%s, %s, %s)",
                (oid, name, email),
                f"Added officer {oid}.",
            )
        elif ch == "3":
            oid = input("OfficerID to update: ").strip()
            name = input("New OfficerName: ").strip()
            email = input("New OfficerEmail: ").strip()
            run_write(
                "UPDATE OFFICER SET OfficerName=%s, OfficerEmail=%s WHERE OfficerID=%s",
                (name, email, oid),
                f"Updated officer {oid}.",
            )
        elif ch == "4":
            oid = input("OfficerID to delete: ").strip()
            run_write(
                "DELETE FROM OFFICER WHERE OfficerID=%s",
                (oid,),
                f"Deleted officer {oid}.",
            )
        elif ch == "0":
            break


# ---------------- EQUIPMENT TYPES ----------------
def equipment_type_menu():
    while True:
        print("\n[Equipment Types] 1:List  2:Add  3:Update  4:Delete  0:Back")
        ch = input("Choice: ").strip()
        if ch == "1":
            run_select("SELECT * FROM EQUIPMENT_TYPE ORDER BY TypeID", title="Equipment Types")
        elif ch == "2":
            tid = input("TypeID: ").strip()
            tname = input("TypeName: ").strip()
            days = int(input("StandardLoanDays: ").strip())
            run_write(
                "INSERT INTO EQUIPMENT_TYPE VALUES (%s, %s, %s)",
                (tid, tname, days),
                f"Added equipment type {tid}.",
            )
        elif ch == "3":
            tid = input("TypeID to update: ").strip()
            tname = input("New TypeName: ").strip()
            days = int(input("New StandardLoanDays: ").strip())
            run_write(
                "UPDATE EQUIPMENT_TYPE SET TypeName=%s, StandardLoanDays=%s WHERE TypeID=%s",
                (tname, days, tid),
                f"Updated equipment type {tid}.",
            )
        elif ch == "4":
            tid = input("TypeID to delete: ").strip()
            run_write(
                "DELETE FROM EQUIPMENT_TYPE WHERE TypeID=%s",
                (tid,),
                f"Deleted equipment type {tid}.",
            )
        elif ch == "0":
            break


# ---------------- LOANS & LOAN ITEMS ----------------
def loan_menu():
    while True:
        print(
            "\n[Loans & Items] 1:List Loans & Items  2:Create Loan+Item  "
            "3:Update Loan Header  4:Record Item Return  5:Delete LoanItem  6:Delete Loan  0:Back"
        )
        ch = input("Choice: ").strip()
        if ch == "1":
            run_select(
                """
                SELECT l.LoanID, l.LoanDate, b.BorrowerName, o.OfficerName,
                       li.EquipmentID, li.DueDate, li.ReturnDate, li.ReturnCondition
                FROM LOAN l
                JOIN BORROWER b ON l.BorrowerID = b.BorrowerID
                JOIN OFFICER o ON l.OfficerID = o.OfficerID
                LEFT JOIN LOAN_ITEM li ON l.LoanID = li.LoanID
                ORDER BY l.LoanID, li.EquipmentID
                """,
                title="Loans and Loan Items",
            )
        elif ch == "2":
            lid = input("LoanID: ").strip()
            ldate = input("LoanDate (YYYY-MM-DD): ").strip()
            bid = input("BorrowerID: ").strip()
            oid = input("OfficerID: ").strip()
            eid = input("EquipmentID: ").strip()
            due = input("DueDate (YYYY-MM-DD): ").strip()
            try:
                with get_conn() as conn:
                    with conn.cursor() as cur:
                        cur.execute("START TRANSACTION")
                        cur.execute(
                            "INSERT INTO LOAN VALUES (%s, %s, %s, %s)",
                            (lid, ldate, bid, oid),
                        )
                        cur.execute(
                            "INSERT INTO LOAN_ITEM (LoanID, EquipmentID, DueDate) VALUES (%s, %s, %s)",
                            (lid, eid, due),
                        )
                        cur.execute(
                            "UPDATE EQUIPMENT SET AvailabilityStatus='On Loan' WHERE EquipmentID=%s",
                            (eid,),
                        )
                        conn.commit()
                        print(f"[OK] Created loan {lid} with item {eid}.")
            except Error as e:
                print(f"[ERROR] {e.msg}")
        elif ch == "3":
            lid = input("LoanID to update: ").strip()
            ldate = input("New LoanDate (YYYY-MM-DD): ").strip()
            oid = input("New OfficerID: ").strip()
            run_write(
                "UPDATE LOAN SET LoanDate=%s, OfficerID=%s WHERE LoanID=%s",
                (ldate, oid, lid),
                f"Updated loan {lid}.",
            )
        elif ch == "4":
            lid = input("LoanID: ").strip()
            eid = input("EquipmentID being returned: ").strip()
            rdate = input("ReturnDate (YYYY-MM-DD): ").strip()
            rcond = input("ReturnCondition: ").strip()
            try:
                with get_conn() as conn:
                    with conn.cursor() as cur:
                        cur.execute("START TRANSACTION")
                        cur.execute(
                            "UPDATE LOAN_ITEM SET ReturnDate=%s, ReturnCondition=%s WHERE LoanID=%s AND EquipmentID=%s",
                            (rdate, rcond, lid, eid),
                        )
                        cur.execute(
                            "UPDATE EQUIPMENT SET ConditionStatus=%s, AvailabilityStatus='Available' WHERE EquipmentID=%s",
                            (rcond, eid),
                        )
                        conn.commit()
                        print(f"[OK] Recorded return for {eid} on loan {lid}.")
            except Error as e:
                print(f"[ERROR] {e.msg}")
        elif ch == "5":
            lid = input("LoanID: ").strip()
            eid = input("EquipmentID to remove from loan: ").strip()
            run_write(
                "DELETE FROM LOAN_ITEM WHERE LoanID=%s AND EquipmentID=%s",
                (lid, eid),
                f"Deleted item {eid} from loan {lid}.",
            )
        elif ch == "6":
            lid = input("LoanID to delete (cascades LOAN_ITEM): ").strip()
            run_write(
                "DELETE FROM LOAN WHERE LoanID=%s",
                (lid,),
                f"Deleted loan {lid}.",
            )
        elif ch == "0":
            break


def main():
    while True:
        print("\n=== Campus Equipment Loan CRUD CLI ===")
        print("1. Borrowers (Student / Staff)")
        print("2. Equipment Items")
        print("3. Officers")
        print("4. Loans & Loan Items")
        print("5. Equipment Types")
        print("0. Exit")
        choice = input("Select module: ").strip()
        if choice == "1":
            borrower_menu()
        elif choice == "2":
            equipment_menu()
        elif choice == "3":
            officer_menu()
        elif choice == "4":
            loan_menu()
        elif choice == "5":
            equipment_type_menu()
        elif choice == "0":
            break


if __name__ == "__main__":
    main()
