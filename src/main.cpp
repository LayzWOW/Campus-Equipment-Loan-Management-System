#include <ftxui/component/component.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>
#include <ftxui/dom/table.hpp>
#include <mysql.h>

#include <string>
#include <vector>

using namespace ftxui;

namespace {

struct DbConfig {
    const char *host = "localhost";
    const char *user = "root";
    const char *password = "";
    const char *database = "CampusLoanDB";
    unsigned int port = 3306;
};

constexpr DbConfig kDbConfig{};

struct QueryResult {
    bool ok = false;
    std::string message;
    std::vector<std::string> headers;
    std::vector<std::vector<std::string>> rows;
    unsigned long long affected_rows = 0;
};

class DbClient {
    public:
    DbClient() = default;

    std::string escape(MYSQL *conn, const std::string &input) const {
        std::string out(input.size() * 2 + 1, '\0');
        unsigned long len = mysql_real_escape_string(
            conn, out.data(), input.c_str(), input.size());
        out.resize(len);
        return "'" + out + "'";
    }

    MYSQL *connect(std::string &err) const {
        MYSQL *conn = mysql_init(nullptr);
        if (!conn) {
            err = "mysql_init() failed";
            return nullptr;
        }
        if (!mysql_real_connect(conn, kDbConfig.host, kDbConfig.user,
                                kDbConfig.password, kDbConfig.database,
                                kDbConfig.port, nullptr, 0)) {
            err = mysql_error(conn);
            mysql_close(conn);
            return nullptr;
        }
        return conn;
    }

    QueryResult select(const std::string &sql) const {
        QueryResult res;
        std::string err;
        MYSQL *conn = connect(err);
        if (!conn) {
            res.message = "[ERROR] " + err;
            return res;
        }
        if (mysql_query(conn, sql.c_str()) != 0) {
            res.message = std::string("[ERROR] ") + mysql_error(conn);
            mysql_close(conn);
            return res;
        }
        MYSQL_RES *result = mysql_store_result(conn);
        if (!result) {
            res.message = std::string("[ERROR] ") + mysql_error(conn);
            mysql_close(conn);
            return res;
        }
        unsigned int num_fields = mysql_num_fields(result);
        MYSQL_FIELD *fields = mysql_fetch_fields(result);
        for (unsigned int i = 0; i < num_fields; ++i) {
            res.headers.emplace_back(fields[i].name ? fields[i].name : "");
        }
        MYSQL_ROW row;
        while ((row = mysql_fetch_row(result)) != nullptr) {
            std::vector<std::string> r;
            r.reserve(num_fields);
            for (unsigned int i = 0; i < num_fields; ++i) {
                r.emplace_back(row[i] ? row[i] : "NULL");
            }
            res.rows.push_back(std::move(r));
        }
        mysql_free_result(result);
        mysql_close(conn);
        res.ok = true;
        res.message = "Loaded " + std::to_string(res.rows.size()) + " row(s).";
        return res;
    }

    QueryResult execute(const std::string &sql,
                        const std::string &ok_msg) const {
        QueryResult res;
        std::string err;
        MYSQL *conn = connect(err);
        if (!conn) {
            res.message = "[ERROR] " + err;
            return res;
        }
        if (mysql_query(conn, sql.c_str()) != 0) {
            res.message = std::string("[BLOCKED / ERROR] ") +
                          mysql_error(conn) + " (code " +
                          std::to_string(mysql_errno(conn)) + ")";
            mysql_close(conn);
            return res;
        }
        res.affected_rows = mysql_affected_rows(conn);
        mysql_close(conn);
        res.ok = true;
        res.message = "[OK] " + ok_msg +
                      " (affected rows: " + std::to_string(res.affected_rows) +
                      ")";
        return res;
    }

    QueryResult execute_tx(const std::vector<std::string> &stmts,
                           const std::string &ok_msg) const {
        QueryResult res;
        std::string err;
        MYSQL *conn = connect(err);
        if (!conn) {
            res.message = "[ERROR] " + err;
            return res;
        }
        if (mysql_query(conn, "START TRANSACTION") != 0) {
            res.message = std::string("[ERROR] ") + mysql_error(conn);
            mysql_close(conn);
            return res;
        }
        for (const auto &s : stmts) {
            if (mysql_query(conn, s.c_str()) != 0) {
                res.message =
                    std::string("[BLOCKED / ERROR] ") + mysql_error(conn);
                mysql_query(conn, "ROLLBACK");
                mysql_close(conn);
                return res;
            }
        }
        if (mysql_query(conn, "COMMIT") != 0) {
            res.message = std::string("[ERROR] ") + mysql_error(conn);
            mysql_query(conn, "ROLLBACK");
            mysql_close(conn);
            return res;
        }
        mysql_close(conn);
        res.ok = true;
        res.message = "[OK] " + ok_msg;
        return res;
    }
};

struct FormModal {
    bool active = false;
    std::string title;
    std::vector<std::string> labels;
    std::vector<std::string> values;
    int action_id = 0;
};

Element render_table_view(const QueryResult &data, const std::string &title) {
    if (!data.ok) {
        return vbox({
            text(title) | bold | color(Color::Cyan),
            separator(),
            text(data.message) | color(Color::Red),
        });
    }
    if (data.rows.empty()) {
        return vbox({
            text(title) | bold | color(Color::Cyan),
            separator(),
            text("(no records)") | dim,
        });
    }
    auto pad_row = [](const std::vector<std::string> &row) {
        std::vector<std::string> out;
        out.reserve(row.size());
        for (const auto &c : row)
            out.push_back(" " + c + " ");
        return out;
    };
    std::vector<std::vector<std::string>> table_data;
    table_data.push_back(pad_row(data.headers));
    for (const auto &r : data.rows) {
        table_data.push_back(pad_row(r));
    }
    Table table(table_data);
    table.SelectAll().Border(LIGHT);
    table.SelectAll().SeparatorVertical(LIGHT);
    table.SelectRow(0).Border(LIGHT);
    table.SelectRow(0).Decorate(bold);
    table.SelectRow(0).DecorateCells(color(Color::Cyan));

    return vbox({
        text(title + " (" + std::to_string(data.rows.size()) + " rows)") |
            bold | color(Color::Cyan),
        separator(),
        table.Render(),
    });
}

} // namespace

int main() {
    auto screen = ScreenInteractive::Fullscreen();
    DbClient db;

    std::vector<std::string> modules = {
        "1. Borrowers (Student / Staff)",
        "2. Equipment Items",
        "3. Officers",
        "4. Loans & Loan Items",
        "5. Equipment Types",
        "6. Reports (2b)",
        "0. Exit",
    };
    int selected_module = 0;
    std::vector<std::string> report_names = {
        "2(b)(i) Borrowers Summary",
        "2(b)(ii) Equipment Details",
        "2(b)(iii) Loan Records",
        "2(b)(iv) Overdue Items",
        "2(b)(v) Quarterly & Annual",
    };
    int selected_report = 0;
    int last_report = -1;
    bool is_reports_mode = false;

    std::string status_msg = "Ready. Use arrow keys / Tab to navigate.";
    bool status_is_error = false;
    std::string current_title = "Campus Equipment Loan Management System";
    QueryResult current_table;

    FormModal modal;
    std::vector<Component> modal_inputs;
    Component modal_container = Container::Vertical({});

    auto set_status = [&](const QueryResult &r) {
        status_msg = r.message;
        status_is_error = !r.ok;
    };

    auto load_borrowers = [&]() {
        current_title = "Borrowers";
        current_table =
            db.select("SELECT b.BorrowerID, b.BorrowerName, b.BorrowerEmail, "
                      "b.BorrowerPhone, "
                      "b.BorrowerType, s.Programme, s.StudyYear, "
                      "st.Department, st.OfficeExtension "
                      "FROM BORROWER b "
                      "LEFT JOIN STUDENT s ON b.BorrowerID = s.BorrowerID "
                      "LEFT JOIN STAFF st ON b.BorrowerID = st.BorrowerID "
                      "ORDER BY b.BorrowerID");
        set_status(current_table);
    };

    auto load_equipment = [&]() {
        current_title = "Equipment Items";
        current_table = db.select(
            "SELECT e.EquipmentID, e.SerialNumber, e.Model, e.ConditionStatus, "
            "e.AvailabilityStatus, e.TypeID, t.TypeName, t.StandardLoanDays "
            "FROM EQUIPMENT e "
            "JOIN EQUIPMENT_TYPE t ON e.TypeID = t.TypeID "
            "ORDER BY e.EquipmentID");
        set_status(current_table);
    };

    auto load_equipment_hist = [&]() {
        current_title = "Equipment Condition History";
        current_table =
            db.select("SELECT * FROM Equipment_Hist ORDER BY HistID DESC");
        set_status(current_table);
    };

    auto load_report_2bi = [&]() {
        current_title = "Report 2(b)(i): Registered Borrowers Summary";
        current_table = db.select(
            "SELECT b.BorrowerType, b.BorrowerID, b.BorrowerName, "
            "COUNT(DISTINCT l.LoanID) AS TotalLoans, "
            "COUNT(DISTINCT CASE WHEN li.ReturnDate IS NULL AND li.LoanID IS "
            "NOT NULL THEN l.LoanID END) AS ActiveLoans, "
            "COUNT(CASE WHEN li.ReturnDate IS NULL AND li.EquipmentID IS NOT "
            "NULL THEN 1 END) AS ItemsBorrowed "
            "FROM BORROWER b "
            "LEFT JOIN LOAN l ON b.BorrowerID = l.BorrowerID "
            "LEFT JOIN LOAN_ITEM li ON l.LoanID = li.LoanID "
            "GROUP BY b.BorrowerType, b.BorrowerID, b.BorrowerName "
            "ORDER BY b.BorrowerType, b.BorrowerID");
        set_status(current_table);
    };

    auto load_report_2bii = [&]() {
        current_title = "Report 2(b)(ii): Equipment Details & Availability";
        current_table = db.select(
            "SELECT e.EquipmentID, e.Model, t.TypeName AS EquipmentType, "
            "e.ConditionStatus AS CurrentCondition, t.StandardLoanDays, "
            "e.AvailabilityStatus "
            "FROM EQUIPMENT e "
            "JOIN EQUIPMENT_TYPE t ON e.TypeID = t.TypeID "
            "ORDER BY e.EquipmentID");
        set_status(current_table);
    };

    auto load_report_2biii = [&]() {
        current_title = "Report 2(b)(iii): Loan Records & Return Details";
        current_table = db.select(
            "SELECT l.LoanID, l.LoanDate, b.BorrowerName, "
            "o.OfficerName AS ProcessingOfficer, e.EquipmentID, e.Model, "
            "li.DueDate, COALESCE(CAST(li.ReturnDate AS CHAR), 'Not Returned') "
            "AS ReturnDate, "
            "COALESCE(li.ReturnCondition, '-') AS ReturnCondition "
            "FROM LOAN l "
            "JOIN BORROWER b ON l.BorrowerID = b.BorrowerID "
            "JOIN OFFICER o ON l.OfficerID = o.OfficerID "
            "JOIN LOAN_ITEM li ON l.LoanID = li.LoanID "
            "JOIN EQUIPMENT e ON li.EquipmentID = e.EquipmentID "
            "ORDER BY l.LoanDate DESC, l.LoanID, e.EquipmentID");
        set_status(current_table);
    };

    auto load_report_2biv = [&]() {
        current_title = "Report 2(b)(iv): Overdue Equipment Items";
        current_table =
            db.select("SELECT l.LoanID, b.BorrowerName, b.BorrowerEmail, "
                      "b.BorrowerPhone, "
                      "e.EquipmentID, e.Model, li.DueDate, "
                      "DATEDIFF(CURDATE(), li.DueDate) AS DaysOverdue "
                      "FROM LOAN l "
                      "JOIN BORROWER b ON l.BorrowerID = b.BorrowerID "
                      "JOIN LOAN_ITEM li ON l.LoanID = li.LoanID "
                      "JOIN EQUIPMENT e ON li.EquipmentID = e.EquipmentID "
                      "WHERE li.ReturnDate IS NULL AND li.DueDate < CURDATE() "
                      "ORDER BY DaysOverdue DESC, l.LoanID");
        set_status(current_table);
    };

    std::string report_start = "2026-01-01";
    std::string report_end = "2026-12-31";

    auto load_report_2bv = [&]() {
        current_title = "Report 2(b)(v): Quarterly & Annual Loans (" +
                        report_start + " to " + report_end + ")";
        current_table =
            db.select("SELECT YEAR(l.LoanDate) AS LoanYear, "
                      "CONCAT('Q', QUARTER(l.LoanDate)) AS Period, "
                      "t.TypeName AS EquipmentType, b.BorrowerType, "
                      "COUNT(DISTINCT l.LoanID) AS TotalLoans, "
                      "COUNT(li.EquipmentID) AS TotalItemsIssued "
                      "FROM LOAN l "
                      "JOIN BORROWER b ON l.BorrowerID = b.BorrowerID "
                      "JOIN LOAN_ITEM li ON l.LoanID = li.LoanID "
                      "JOIN EQUIPMENT e ON li.EquipmentID = e.EquipmentID "
                      "JOIN EQUIPMENT_TYPE t ON e.TypeID = t.TypeID "
                      "WHERE l.LoanDate BETWEEN '" +
                      report_start + "' AND '" + report_end +
                      "' "
                      "GROUP BY YEAR(l.LoanDate), QUARTER(l.LoanDate), "
                      "t.TypeName, b.BorrowerType "
                      "UNION ALL "
                      "SELECT YEAR(l.LoanDate) AS LoanYear, "
                      "'ANNUAL' AS Period, "
                      "t.TypeName AS EquipmentType, b.BorrowerType, "
                      "COUNT(DISTINCT l.LoanID) AS TotalLoans, "
                      "COUNT(li.EquipmentID) AS TotalItemsIssued "
                      "FROM LOAN l "
                      "JOIN BORROWER b ON l.BorrowerID = b.BorrowerID "
                      "JOIN LOAN_ITEM li ON l.LoanID = li.LoanID "
                      "JOIN EQUIPMENT e ON li.EquipmentID = e.EquipmentID "
                      "JOIN EQUIPMENT_TYPE t ON e.TypeID = t.TypeID "
                      "WHERE l.LoanDate BETWEEN '" +
                      report_start + "' AND '" + report_end +
                      "' "
                      "GROUP BY YEAR(l.LoanDate), t.TypeName, b.BorrowerType "
                      "ORDER BY LoanYear, Period, EquipmentType, BorrowerType");
        set_status(current_table);
    };

    auto load_officers = [&]() {
        current_title = "Officers";
        current_table = db.select("SELECT * FROM OFFICER ORDER BY OfficerID");
        set_status(current_table);
    };

    auto load_loans = [&]() {
        current_title = "Loans & Loan Items";
        current_table = db.select(
            "SELECT l.LoanID, l.LoanDate, b.BorrowerName, o.OfficerName, "
            "li.EquipmentID, li.DueDate, li.ReturnDate, li.ReturnCondition "
            "FROM LOAN l "
            "JOIN BORROWER b ON l.BorrowerID = b.BorrowerID "
            "JOIN OFFICER o ON l.OfficerID = o.OfficerID "
            "LEFT JOIN LOAN_ITEM li ON l.LoanID = li.LoanID "
            "ORDER BY l.LoanID, li.EquipmentID");
        set_status(current_table);
    };

    auto load_types = [&]() {
        current_title = "Equipment Types";
        current_table =
            db.select("SELECT * FROM EQUIPMENT_TYPE ORDER BY TypeID");
        set_status(current_table);
    };

    auto open_form = [&](int action_id, const std::string &title,
                         std::vector<std::string> labels) {
        modal.active = true;
        modal.action_id = action_id;
        modal.title = title;
        modal.labels = std::move(labels);
        modal.values.assign(modal.labels.size(), "");
        modal_inputs.clear();
        modal_container->DetachAllChildren();
        for (size_t i = 0; i < modal.labels.size(); ++i) {
            auto inp = Input(&modal.values[i], modal.labels[i]);
            modal_inputs.push_back(inp);
            modal_container->Add(inp);
        }
    };

    auto submit_form = [&]() {
        std::string err;
        MYSQL *conn = db.connect(err);
        if (!conn) {
            status_msg = "[ERROR] " + err;
            status_is_error = true;
            modal.active = false;
            return;
        }
        auto esc = [&](size_t idx) {
            return db.escape(conn, modal.values[idx]);
        };

        QueryResult r;
        switch (modal.action_id) {
        case 101: { // Add Borrower
            std::string btype = modal.values[4];
            if (btype != "Student" && btype != "Staff") {
                r.ok = false;
                r.message = "[ERROR] BorrowerType must be Student or Staff.";
                break;
            }
            std::vector<std::string> stmts = {
                "INSERT INTO BORROWER VALUES (" + esc(0) + ", " + esc(1) +
                ", " + esc(2) + ", " + esc(3) + ", " + esc(4) + ")"};
            if (btype == "Student") {
                int study_year = 0;
                try {
                    size_t pos = 0;
                    study_year = std::stoi(modal.values[6], &pos);
                    if (pos != modal.values[6].size() || study_year <= 0)
                        throw std::invalid_argument("bad");
                } catch (...) {
                    mysql_close(conn);
                    conn = nullptr;
                    r = {false, "StudyYear must be a positive integer."};
                    break;
                }
                stmts.push_back("INSERT INTO STUDENT VALUES (" + esc(0) + ", " +
                                esc(5) + ", " + std::to_string(study_year) +
                                ")");
            } else {
                stmts.push_back("INSERT INTO STAFF VALUES (" + esc(0) + ", " +
                                esc(5) + ", " + esc(6) + ")");
            }
            mysql_close(conn);
            conn = nullptr;
            r = db.execute_tx(stmts, "Added " + btype + " borrower " +
                                         modal.values[0] + ".");
            if (r.ok)
                load_borrowers();
            break;
        }
        case 102: { // Update Borrower
            std::string sql = "UPDATE BORROWER SET BorrowerPhone=" + esc(1) +
                              ", BorrowerEmail=" + esc(2) +
                              " WHERE BorrowerID=" + esc(0);
            mysql_close(conn);
            conn = nullptr;
            r = db.execute(sql, "Updated borrower " + modal.values[0] + ".");
            if (r.ok)
                load_borrowers();
            break;
        }
        case 103: { // Delete Borrower
            std::string sql = "DELETE FROM BORROWER WHERE BorrowerID=" + esc(0);
            mysql_close(conn);
            conn = nullptr;
            r = db.execute(sql, "Deleted borrower " + modal.values[0] + ".");
            if (r.ok)
                load_borrowers();
            break;
        }
        case 201: { // Add Equipment (always starts Available)
            std::string sql =
                "INSERT INTO EQUIPMENT (EquipmentID, SerialNumber, Model, "
                "ConditionStatus, AvailabilityStatus, TypeID) VALUES (" +
                esc(0) + ", " + esc(1) + ", " + esc(2) + ", " + esc(3) +
                ", 'Available', " + esc(4) + ")";
            mysql_close(conn);
            conn = nullptr;
            r = db.execute(sql, "Added equipment " + modal.values[0] + ".");
            if (r.ok)
                load_equipment();
            break;
        }
        case 202: { // Update Equipment (ConditionStatus only)
            std::string sql = "UPDATE EQUIPMENT SET ConditionStatus=" + esc(1) +
                              " WHERE EquipmentID=" + esc(0);
            mysql_close(conn);
            conn = nullptr;
            r = db.execute(sql, "Updated equipment " + modal.values[0] + ".");
            if (r.ok)
                load_equipment();
            break;
        }
        case 203: { // Delete Equipment
            std::string sql =
                "DELETE FROM EQUIPMENT WHERE EquipmentID=" + esc(0);
            mysql_close(conn);
            conn = nullptr;
            r = db.execute(sql, "Deleted equipment " + modal.values[0] + ".");
            if (r.ok)
                load_equipment();
            break;
        }
        case 301: { // Add Officer
            std::string sql = "INSERT INTO OFFICER VALUES (" + esc(0) + ", " +
                              esc(1) + ", " + esc(2) + ")";
            mysql_close(conn);
            conn = nullptr;
            r = db.execute(sql, "Added officer " + modal.values[0] + ".");
            if (r.ok)
                load_officers();
            break;
        }
        case 302: { // Update Officer
            std::string sql = "UPDATE OFFICER SET OfficerName=" + esc(1) +
                              ", OfficerEmail=" + esc(2) +
                              " WHERE OfficerID=" + esc(0);
            mysql_close(conn);
            conn = nullptr;
            r = db.execute(sql, "Updated officer " + modal.values[0] + ".");
            if (r.ok)
                load_officers();
            break;
        }
        case 303: { // Delete Officer
            std::string sql = "DELETE FROM OFFICER WHERE OfficerID=" + esc(0);
            mysql_close(conn);
            conn = nullptr;
            r = db.execute(sql, "Deleted officer " + modal.values[0] + ".");
            if (r.ok)
                load_officers();
            break;
        }
        case 401: { // Create Loan + Items (multi-item, row-locked)
            std::vector<std::string> eq_ids;
            {
                std::string cur;
                for (char c : modal.values[4]) {
                    if (c == ',') {
                        size_t a = cur.find_first_not_of(" \t");
                        size_t b = cur.find_last_not_of(" \t");
                        if (a != std::string::npos)
                            eq_ids.push_back(cur.substr(a, b - a + 1));
                        cur.clear();
                    } else {
                        cur.push_back(c);
                    }
                }
                size_t a = cur.find_first_not_of(" \t");
                size_t b = cur.find_last_not_of(" \t");
                if (a != std::string::npos)
                    eq_ids.push_back(cur.substr(a, b - a + 1));
            }
            if (eq_ids.empty()) {
                mysql_close(conn);
                conn = nullptr;
                r = {false, "Please enter at least one EquipmentID."};
                break;
            }
            std::sort(eq_ids.begin(), eq_ids.end());
            if (mysql_query(conn, "START TRANSACTION") != 0) {
                r = {false, mysql_error(conn)};
                mysql_close(conn);
                conn = nullptr;
                break;
            }
            bool tx_ok = true;
            std::string tx_err;
            auto esc_val = [&](const std::string &v) {
                std::string buf(v.size() * 2 + 1, '\0');
                unsigned long n = mysql_real_escape_string(conn, buf.data(),
                                                           v.c_str(), v.size());
                buf.resize(n);
                return "'" + buf + "'";
            };
            for (const auto &eq : eq_ids) {
                std::string q = "SELECT AvailabilityStatus FROM EQUIPMENT "
                                "WHERE EquipmentID=" +
                                esc_val(eq) + " FOR UPDATE";
                if (mysql_query(conn, q.c_str()) != 0) {
                    tx_ok = false;
                    tx_err = mysql_error(conn);
                    break;
                }
                MYSQL_RES *res = mysql_store_result(conn);
                MYSQL_ROW row = res ? mysql_fetch_row(res) : nullptr;
                if (!row) {
                    if (res)
                        mysql_free_result(res);
                    tx_ok = false;
                    tx_err = "EquipmentID '" + eq + "' not found.";
                    break;
                }
                std::string avail = row[0] ? row[0] : "";
                mysql_free_result(res);
                if (avail != "Available") {
                    tx_ok = false;
                    tx_err = "Equipment '" + eq + "' is not Available (" +
                             avail + ").";
                    break;
                }
                std::string q2 =
                    "SELECT 1 FROM LOAN_ITEM WHERE EquipmentID=" + esc_val(eq) +
                    " AND ReturnDate IS NULL LIMIT 1 FOR UPDATE";
                if (mysql_query(conn, q2.c_str()) != 0) {
                    tx_ok = false;
                    tx_err = mysql_error(conn);
                    break;
                }
                MYSQL_RES *res2 = mysql_store_result(conn);
                bool has_active = res2 && mysql_fetch_row(res2) != nullptr;
                if (res2)
                    mysql_free_result(res2);
                if (has_active) {
                    tx_ok = false;
                    tx_err =
                        "Equipment '" + eq + "' already has an active loan.";
                    break;
                }
            }
            if (tx_ok) {
                std::string ins_loan = "INSERT INTO LOAN VALUES (" + esc(0) +
                                       ", " + esc(1) + ", " + esc(2) + ", " +
                                       esc(3) + ")";
                if (mysql_query(conn, ins_loan.c_str()) != 0) {
                    tx_ok = false;
                    tx_err = mysql_error(conn);
                }
            }
            if (tx_ok) {
                for (const auto &eq : eq_ids) {
                    std::string ins_item =
                        "INSERT INTO LOAN_ITEM (LoanID, EquipmentID, DueDate) "
                        "VALUES (" +
                        esc(0) + ", " + esc_val(eq) + ", " + esc(5) + ")";
                    std::string upd_eq =
                        "UPDATE EQUIPMENT SET AvailabilityStatus='On Loan' "
                        "WHERE EquipmentID=" +
                        esc_val(eq);
                    if (mysql_query(conn, ins_item.c_str()) != 0 ||
                        mysql_query(conn, upd_eq.c_str()) != 0) {
                        tx_ok = false;
                        tx_err = mysql_error(conn);
                        break;
                    }
                }
            }
            if (tx_ok) {
                if (mysql_query(conn, "COMMIT") != 0) {
                    tx_ok = false;
                    tx_err = mysql_error(conn);
                }
            } else {
                mysql_query(conn, "ROLLBACK");
            }
            mysql_close(conn);
            conn = nullptr;
            if (tx_ok)
                r = {true, "Created loan " + modal.values[0] + " with " +
                               std::to_string(eq_ids.size()) + " item(s)."};
            else
                r = {false, tx_err};
            if (r.ok)
                load_loans();
            break;
        }
        case 402: { // Record Item Return (validated)
            if (mysql_query(conn, "START TRANSACTION") != 0) {
                r = {false, mysql_error(conn)};
                mysql_close(conn);
                conn = nullptr;
                break;
            }
            bool tx_ok = true;
            std::string tx_err;
            std::string q =
                "SELECT li.ReturnDate, l.LoanDate FROM LOAN_ITEM li "
                "JOIN LOAN l ON l.LoanID = li.LoanID "
                "WHERE li.LoanID=" +
                esc(0) + " AND li.EquipmentID=" + esc(1) + " FOR UPDATE";
            if (mysql_query(conn, q.c_str()) != 0) {
                tx_ok = false;
                tx_err = mysql_error(conn);
            } else {
                MYSQL_RES *res = mysql_store_result(conn);
                MYSQL_ROW row = res ? mysql_fetch_row(res) : nullptr;
                if (!row) {
                    tx_ok = false;
                    tx_err = "Loan item not found for LoanID '" +
                             modal.values[0] + "' and EquipmentID '" +
                             modal.values[1] + "'.";
                } else if (row[0] != nullptr) {
                    tx_ok = false;
                    tx_err = "Equipment '" + modal.values[1] + "' on loan '" +
                             modal.values[0] + "' was already returned.";
                } else if (row[1] != nullptr &&
                           modal.values[2] < std::string(row[1])) {
                    tx_ok = false;
                    tx_err = "ReturnDate (" + modal.values[2] +
                             ") cannot be before LoanDate (" +
                             std::string(row[1]) + ").";
                }
                if (res)
                    mysql_free_result(res);
            }
            if (tx_ok) {
                std::string u1 = "UPDATE LOAN_ITEM SET ReturnDate=" + esc(2) +
                                 ", ReturnCondition=" + esc(3) +
                                 " WHERE LoanID=" + esc(0) +
                                 " AND EquipmentID=" + esc(1);
                std::string u2 =
                    "UPDATE EQUIPMENT SET ConditionStatus=" + esc(3) +
                    ", AvailabilityStatus='Available' WHERE EquipmentID=" +
                    esc(1);
                if (mysql_query(conn, u1.c_str()) != 0 ||
                    mysql_query(conn, u2.c_str()) != 0) {
                    tx_ok = false;
                    tx_err = mysql_error(conn);
                }
            }
            if (tx_ok) {
                if (mysql_query(conn, "COMMIT") != 0) {
                    tx_ok = false;
                    tx_err = mysql_error(conn);
                }
            } else {
                mysql_query(conn, "ROLLBACK");
            }
            mysql_close(conn);
            conn = nullptr;
            if (tx_ok)
                r = {true, "Recorded return for " + modal.values[1] +
                               " on loan " + modal.values[0] + "."};
            else
                r = {false, tx_err};
            if (r.ok)
                load_loans();
            break;
        }
        case 403: { // Delete Loan (reset unreturned equipment to Available)
            if (mysql_query(conn, "START TRANSACTION") != 0) {
                r = {false, mysql_error(conn)};
                mysql_close(conn);
                conn = nullptr;
                break;
            }
            bool tx_ok = true;
            std::string tx_err;
            std::vector<std::string> unreturned;
            std::string q =
                "SELECT EquipmentID FROM LOAN_ITEM WHERE LoanID=" + esc(0) +
                " AND ReturnDate IS NULL FOR UPDATE";
            if (mysql_query(conn, q.c_str()) != 0) {
                tx_ok = false;
                tx_err = mysql_error(conn);
            } else {
                MYSQL_RES *res = mysql_store_result(conn);
                if (res) {
                    MYSQL_ROW row;
                    while ((row = mysql_fetch_row(res))) {
                        if (row[0])
                            unreturned.emplace_back(row[0]);
                    }
                    mysql_free_result(res);
                }
            }
            if (tx_ok) {
                std::string del = "DELETE FROM LOAN WHERE LoanID=" + esc(0);
                if (mysql_query(conn, del.c_str()) != 0) {
                    tx_ok = false;
                    tx_err = mysql_error(conn);
                } else if (mysql_affected_rows(conn) == 0) {
                    tx_ok = false;
                    tx_err = "LoanID '" + modal.values[0] + "' not found.";
                }
            }
            if (tx_ok) {
                for (const auto &eq : unreturned) {
                    std::string buf(eq.size() * 2 + 1, '\0');
                    unsigned long n = mysql_real_escape_string(
                        conn, buf.data(), eq.c_str(), eq.size());
                    buf.resize(n);
                    std::string upd =
                        "UPDATE EQUIPMENT SET AvailabilityStatus='Available' "
                        "WHERE EquipmentID='" +
                        buf + "'";
                    if (mysql_query(conn, upd.c_str()) != 0) {
                        tx_ok = false;
                        tx_err = mysql_error(conn);
                        break;
                    }
                }
            }
            if (tx_ok) {
                if (mysql_query(conn, "COMMIT") != 0) {
                    tx_ok = false;
                    tx_err = mysql_error(conn);
                }
            } else {
                mysql_query(conn, "ROLLBACK");
            }
            mysql_close(conn);
            conn = nullptr;
            if (tx_ok)
                r = {true, "Deleted loan " + modal.values[0] + "."};
            else
                r = {false, tx_err};
            if (r.ok)
                load_loans();
            break;
        }
        case 501: { // Add Equipment Type
            int days = 0;
            try {
                size_t pos = 0;
                days = std::stoi(modal.values[2], &pos);
                if (pos != modal.values[2].size() || days <= 0)
                    throw std::invalid_argument("bad");
            } catch (...) {
                mysql_close(conn);
                conn = nullptr;
                r = {false, "StandardLoanDays must be a positive integer."};
                break;
            }
            std::string sql = "INSERT INTO EQUIPMENT_TYPE VALUES (" + esc(0) +
                              ", " + esc(1) + ", " + std::to_string(days) + ")";
            mysql_close(conn);
            conn = nullptr;
            r = db.execute(sql,
                           "Added equipment type " + modal.values[0] + ".");
            if (r.ok)
                load_types();
            break;
        }
        case 502: { // Update Equipment Type
            int days = 0;
            try {
                size_t pos = 0;
                days = std::stoi(modal.values[2], &pos);
                if (pos != modal.values[2].size() || days <= 0)
                    throw std::invalid_argument("bad");
            } catch (...) {
                mysql_close(conn);
                conn = nullptr;
                r = {false, "StandardLoanDays must be a positive integer."};
                break;
            }
            std::string sql = "UPDATE EQUIPMENT_TYPE SET TypeName=" + esc(1) +
                              ", StandardLoanDays=" + std::to_string(days) +
                              " WHERE TypeID=" + esc(0);
            mysql_close(conn);
            conn = nullptr;
            r = db.execute(sql,
                           "Updated equipment type " + modal.values[0] + ".");
            if (r.ok)
                load_types();
            break;
        }
        case 503: { // Delete Equipment Type
            std::string sql =
                "DELETE FROM EQUIPMENT_TYPE WHERE TypeID=" + esc(0);
            mysql_close(conn);
            conn = nullptr;
            r = db.execute(sql,
                           "Deleted equipment type " + modal.values[0] + ".");
            if (r.ok)
                load_types();
            break;
        }
        case 601: { // Report 2(b)(v) Date Range
            auto valid_date = [](const std::string &s) {
                if (s.size() != 10 || s[4] != '-' || s[7] != '-')
                    return false;
                for (size_t i : {0, 1, 2, 3, 5, 6, 8, 9})
                    if (!isdigit((unsigned char)s[i]))
                        return false;
                int m = std::stoi(s.substr(5, 2)),
                    d = std::stoi(s.substr(8, 2));
                return m >= 1 && m <= 12 && d >= 1 && d <= 31;
            };
            if (!valid_date(modal.values[0]) || !valid_date(modal.values[1]) ||
                modal.values[0] > modal.values[1]) {
                r = {false, "Dates must be YYYY-MM-DD, and start must not be "
                            "after end."};
                break;
            }
            report_start = modal.values[0];
            report_end = modal.values[1];
            mysql_close(conn);
            conn = nullptr;
            load_report_2bv();
            modal.active = false;
            return;
        }
        }
        if (conn)
            mysql_close(conn);
        set_status(r);
        modal.active = false;
    };

    auto load_selected_module = [&] {
        if (selected_module == 0)
            load_borrowers();
        else if (selected_module == 1)
            load_equipment();
        else if (selected_module == 2)
            load_officers();
        else if (selected_module == 3)
            load_loans();
        else if (selected_module == 4)
            load_types();
        else if (selected_module == 5) {
            is_reports_mode = true;
            last_report = selected_report;
            if (selected_report == 0)
                load_report_2bi();
            else if (selected_report == 1)
                load_report_2bii();
            else if (selected_report == 2)
                load_report_2biii();
            else if (selected_report == 3)
                load_report_2biv();
            else if (selected_report == 4)
                load_report_2bv();
        } else if (selected_module == 6)
            screen.ExitLoopClosure()();
        if (selected_module != 5)
            is_reports_mode = false;
    };

    MenuOption menu_opt;
    menu_opt.entries_option.transform = [](const EntryState &state) {
        std::string prefix = (state.active || state.focused) ? "> " : "  ";
        auto elem = text(prefix + state.label);
        if (state.active)
            elem = elem | bold | color(Color::Cyan);
        else if (state.focused)
            elem = elem | color(Color::Yellow);
        return elem;
    };
    menu_opt.on_change = load_selected_module;
    menu_opt.on_enter = [&] {
        if (selected_module == 6)
            screen.ExitLoopClosure()();
        else
            load_selected_module();
    };
    auto menu = Menu(&modules, &selected_module, menu_opt);

    ButtonOption btn_opt;
    btn_opt.transform = [](const EntryState &s) {
        auto elem = text(" " + s.label + " ");
        if (s.focused)
            elem = elem | bold | color(Color::Yellow);
        return elem | borderRounded;
    };

    bool sidebar_open = true;
    std::string sidebar_btn_label = "Menu";
    auto btn_toggle_sidebar = Button(
        &sidebar_btn_label, [&] { sidebar_open = !sidebar_open; }, btn_opt);

    auto btn_list = Button("List", load_selected_module, btn_opt);

    auto btn_add = Button(
        "Add",
        [&] {
            if (selected_module == 0)
                open_form(101, "Add Borrower",
                          {"BorrowerID", "Name", "Email", "Phone",
                           "Type (Student/Staff)", "Programme / Department",
                           "StudyYear / OfficeExtension"});
            else if (selected_module == 1)
                open_form(201, "Add Equipment",
                          {"EquipmentID", "SerialNumber", "Model",
                           "ConditionStatus", "TypeID"});
            else if (selected_module == 2)
                open_form(301, "Add Officer",
                          {"OfficerID", "OfficerName", "OfficerEmail"});
            else if (selected_module == 3)
                open_form(401, "Create Loan + Items",
                          {"LoanID", "LoanDate (YYYY-MM-DD)", "BorrowerID",
                           "OfficerID", "EquipmentIDs (comma-separated)",
                           "DueDate (YYYY-MM-DD)"});
            else if (selected_module == 4)
                open_form(501, "Add Equipment Type",
                          {"TypeID", "TypeName", "StandardLoanDays"});
        },
        btn_opt);

    auto btn_update = Button(
        "Update / Return",
        [&] {
            if (selected_module == 0)
                open_form(102, "Update Borrower",
                          {"BorrowerID", "New Phone", "New Email"});
            else if (selected_module == 1)
                open_form(202, "Update Equipment",
                          {"EquipmentID", "New ConditionStatus"});
            else if (selected_module == 2)
                open_form(302, "Update Officer",
                          {"OfficerID", "New OfficerName", "New OfficerEmail"});
            else if (selected_module == 3)
                open_form(402, "Record Item Return",
                          {"LoanID", "EquipmentID", "ReturnDate (YYYY-MM-DD)",
                           "ReturnCondition"});
            else if (selected_module == 4)
                open_form(502, "Update Equipment Type",
                          {"TypeID", "New TypeName", "New StandardLoanDays"});
            else if (selected_module == 5 && selected_report == 4)
                open_form(601, "Report 2(b)(v) Date Range",
                          {"StartDate (YYYY-MM-DD)", "EndDate (YYYY-MM-DD)"});
        },
        btn_opt);

    auto btn_delete = Button(
        "Delete",
        [&] {
            if (selected_module == 0)
                open_form(103, "Delete Borrower", {"BorrowerID"});
            else if (selected_module == 1)
                open_form(203, "Delete Equipment", {"EquipmentID"});
            else if (selected_module == 2)
                open_form(303, "Delete Officer", {"OfficerID"});
            else if (selected_module == 3)
                open_form(403, "Delete Loan", {"LoanID"});
            else if (selected_module == 4)
                open_form(503, "Delete Equipment Type", {"TypeID"});
        },
        btn_opt);

    auto btn_hist = Button("History", [&] { load_equipment_hist(); }, btn_opt);

    auto report_dropdown = Dropdown(&report_names, &selected_report);
    auto actions_row =
        Container::Horizontal({btn_list, btn_add,
                               btn_update, btn_delete, btn_hist,
                               Maybe(report_dropdown, &is_reports_mode)});
    auto btn_submit = Button("Submit", submit_form, btn_opt);
    auto btn_cancel = Button("Cancel", [&] { modal.active = false; }, btn_opt);
    auto modal_buttons = Container::Horizontal({btn_submit, btn_cancel});
    auto modal_full = Container::Vertical({modal_container, modal_buttons});

    auto menu_maybe = Maybe(menu, &sidebar_open);
    auto sidebar_container = Container::Vertical({btn_toggle_sidebar, menu_maybe});
    auto main_container = Container::Vertical({
        Container::Horizontal({sidebar_container, actions_row}),
        modal_full,
    });

    auto renderer = Renderer(main_container, [&] {
        if (is_reports_mode && selected_report != last_report) {
            load_selected_module();
        }
        auto header =
            text(" Campus Equipment Loan Management System (C++ / FTXUI) ") |
            bold | color(Color::Cyan);
        auto sidebar =
            sidebar_open
                ? vbox({
                      hbox({text("Modules") | bold | color(Color::Yellow) | flex,
                            btn_toggle_sidebar->Render()}),
                      separator(),
                      menu->Render(),
                  }) |
                      borderRounded | size(WIDTH, EQUAL, 34)
                : vbox({
                      btn_toggle_sidebar->Render(),
                  }) |
                      borderRounded | size(WIDTH, EQUAL, 10);

        auto content =
            vbox({
                actions_row->Render(),
                separator(),
                render_table_view(current_table, current_title) | flex,
            }) |
            borderRounded | flex;

        auto status_bar = text(" " + status_msg) |
                          color(status_is_error ? Color::Red : Color::Green) |
                          borderRounded;

        auto main_area =
            sidebar_open ? hbox({sidebar, content}) | flex : content;
        auto base = vbox({
            header,
            main_area,
            status_bar,
        });

        if (modal.active) {
            Elements form_rows;
            for (size_t i = 0; i < modal.labels.size(); ++i) {
                form_rows.push_back(hbox({
                    text(modal.labels[i] + ": ") | size(WIDTH, EQUAL, 36),
                    modal_inputs[i]->Render() | borderRounded | flex,
                }));
            }
            auto dialog =
                vbox({
                    text(" " + modal.title + " ") | bold | color(Color::Cyan),
                    separator(),
                    vbox(std::move(form_rows)),
                    separator(),
                    modal_buttons->Render(),
                }) |
                borderRounded | size(WIDTH, GREATER_THAN, 60) | clear_under |
                center;
            return dbox({base, dialog});
        }

        return base;
    });

    load_borrowers();
    screen.Loop(renderer);
    return 0;
}
