#include <mysql.h>
#include <ftxui/component/component.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>
#include <ftxui/dom/table.hpp>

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
        for (const auto &c : row) out.push_back(" " + c + " ");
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
        "1. Borrowers (Student / Staff)", "2. Equipment Items", "3. Officers",
        "4. Loans & Loan Items",          "5. Equipment Types", "0. Exit",
    };
    int selected_module = 0;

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
            "e.AvailabilityStatus, e.TypeID, t.TypeName "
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
                stmts.push_back("INSERT INTO STUDENT VALUES (" + esc(0) + ", " +
                                esc(5) + ", " + modal.values[6] + ")");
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
        case 201: { // Add Equipment
            std::string sql =
                "INSERT INTO EQUIPMENT (EquipmentID, SerialNumber, Model, "
                "ConditionStatus, AvailabilityStatus, TypeID) VALUES (" +
                esc(0) + ", " + esc(1) + ", " + esc(2) + ", " + esc(3) + ", " +
                esc(4) + ", " + esc(5) + ")";
            mysql_close(conn);
            conn = nullptr;
            r = db.execute(sql, "Added equipment " + modal.values[0] + ".");
            if (r.ok)
                load_equipment();
            break;
        }
        case 202: { // Update Equipment
            std::string sql = "UPDATE EQUIPMENT SET ConditionStatus=" + esc(1) +
                              ", AvailabilityStatus=" + esc(2) +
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
        case 401: { // Create Loan + Item
            std::vector<std::string> stmts = {
                "INSERT INTO LOAN VALUES (" + esc(0) + ", " + esc(1) + ", " +
                    esc(2) + ", " + esc(3) + ")",
                "INSERT INTO LOAN_ITEM (LoanID, EquipmentID, DueDate) VALUES "
                "(" +
                    esc(0) + ", " + esc(4) + ", " + esc(5) + ")",
                "UPDATE EQUIPMENT SET AvailabilityStatus='On Loan' WHERE "
                "EquipmentID=" +
                    esc(4),
            };
            mysql_close(conn);
            conn = nullptr;
            r = db.execute_tx(stmts, "Created loan " + modal.values[0] +
                                         " with item " + modal.values[4] + ".");
            if (r.ok)
                load_loans();
            break;
        }
        case 402: { // Record Item Return
            std::vector<std::string> stmts = {
                "UPDATE LOAN_ITEM SET ReturnDate=" + esc(2) +
                    ", ReturnCondition=" + esc(3) + " WHERE LoanID=" + esc(0) +
                    " AND EquipmentID=" + esc(1),
                "UPDATE EQUIPMENT SET ConditionStatus=" + esc(3) +
                    ", AvailabilityStatus='Available' WHERE EquipmentID=" +
                    esc(1),
            };
            mysql_close(conn);
            conn = nullptr;
            r = db.execute_tx(stmts, "Recorded return for " + modal.values[1] +
                                         " on loan " + modal.values[0] + ".");
            if (r.ok)
                load_loans();
            break;
        }
        case 403: { // Delete Loan
            std::string sql = "DELETE FROM LOAN WHERE LoanID=" + esc(0);
            mysql_close(conn);
            conn = nullptr;
            r = db.execute(sql, "Deleted loan " + modal.values[0] + ".");
            if (r.ok)
                load_loans();
            break;
        }
        case 501: { // Add Equipment Type
            std::string sql = "INSERT INTO EQUIPMENT_TYPE VALUES (" + esc(0) +
                              ", " + esc(1) + ", " + modal.values[2] + ")";
            mysql_close(conn);
            conn = nullptr;
            r = db.execute(sql,
                           "Added equipment type " + modal.values[0] + ".");
            if (r.ok)
                load_types();
            break;
        }
        case 502: { // Update Equipment Type
            std::string sql = "UPDATE EQUIPMENT_TYPE SET TypeName=" + esc(1) +
                              ", StandardLoanDays=" + modal.values[2] +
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
        else if (selected_module == 5)
            screen.ExitLoopClosure()();
    };

    MenuOption menu_opt;
    menu_opt.entries_option.transform = [](const EntryState& state) {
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
        if (selected_module == 5)
            screen.ExitLoopClosure()();
        else
            load_selected_module();
    };
    auto menu = Menu(&modules, &selected_module, menu_opt);

    ButtonOption btn_opt;
    btn_opt.transform = [](const EntryState& s) {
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

    auto btn_add = Button("Add", [&] {
        if (selected_module == 0)
            open_form(101, "Add Borrower",
                      {"BorrowerID", "Name", "Email", "Phone",
                       "Type (Student/Staff)", "Programme / Department",
                       "StudyYear / OfficeExtension"});
        else if (selected_module == 1)
            open_form(201, "Add Equipment",
                      {"EquipmentID", "SerialNumber", "Model",
                       "ConditionStatus",
                       "AvailabilityStatus (Available/On Loan)", "TypeID"});
        else if (selected_module == 2)
            open_form(301, "Add Officer",
                      {"OfficerID", "OfficerName", "OfficerEmail"});
        else if (selected_module == 3)
            open_form(401, "Create Loan + Item",
                      {"LoanID", "LoanDate (YYYY-MM-DD)", "BorrowerID",
                       "OfficerID", "EquipmentID", "DueDate (YYYY-MM-DD)"});
        else if (selected_module == 4)
            open_form(501, "Add Equipment Type",
                      {"TypeID", "TypeName", "StandardLoanDays"});
    }, btn_opt);

    auto btn_update = Button("Update / Return", [&] {
        if (selected_module == 0)
            open_form(102, "Update Borrower",
                      {"BorrowerID", "New Phone", "New Email"});
        else if (selected_module == 1)
            open_form(202, "Update Equipment",
                      {"EquipmentID", "New ConditionStatus",
                       "New AvailabilityStatus (Available/On Loan)"});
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
    }, btn_opt);

    auto btn_delete = Button("Delete", [&] {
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
    }, btn_opt);

    auto btn_hist = Button("History", [&] { load_equipment_hist(); }, btn_opt);

    auto actions_row = Container::Horizontal(
        {btn_toggle_sidebar, btn_list, btn_add, btn_update, btn_delete, btn_hist});
    auto btn_submit = Button("Submit", submit_form, btn_opt);
    auto btn_cancel = Button("Cancel", [&] { modal.active = false; }, btn_opt);
    auto modal_buttons = Container::Horizontal({btn_submit, btn_cancel});
    auto modal_full = Container::Vertical({modal_container, modal_buttons});

    auto menu_maybe = Maybe(menu, &sidebar_open);
    auto main_container = Container::Vertical({
        Container::Horizontal({menu_maybe, actions_row}),
        modal_full,
    });

    auto renderer = Renderer(main_container, [&] {
        auto header =
            text(" Campus Equipment Loan Management System (C++ / FTXUI) ") |
            bold | color(Color::Cyan);
        auto sidebar = vbox({
                           text("Modules") | bold | color(Color::Yellow),
                           separator(),
                           menu->Render(),
                       }) |
                       borderRounded | size(WIDTH, EQUAL, 34);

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

        auto main_area = sidebar_open ? hbox({sidebar, content}) | flex : content;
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
                borderRounded | size(WIDTH, GREATER_THAN, 60) | clear_under | center;
            return dbox({base, dialog});
        }

        return base;
    });

    load_borrowers();
    screen.Loop(renderer);
    return 0;
}
