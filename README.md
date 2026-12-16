# Campus Equipment Loan Management System

A C++17 / FTXUI terminal application backed by MariaDB/MySQL.

## 1. Load the Database

Make sure MariaDB/MySQL is running, then load the schema and sample data from `sql/`:

```bash
mysql -u root < sql/01_setup_db.sql
```

*(If using XAMPP on Linux, use `/opt/lampp/bin/mysql -u root < sql/01_setup_db.sql`.)*

Other SQL scripts in `sql/`:
- `01_setup_db.sql` — Resets and creates `CampusLoanDB`, tables, triggers, and seed data.
- `02_time_variant_1c.sql` — Time-variant history test query (`mysql --force CampusLoanDB < sql/02_time_variant_1c.sql`).
- `03_reports_2b.sql` — Standalone SQL versions of the 2(b) reports (also built into the app's sidebar).
- `04_transactions_2ci.sql` — Transaction demo (adds loan `L007`; run once per fresh setup).
- `05_locking_2cii.sql` — Two-terminal locking demo (paste step by step into two `mysql` sessions).

## 2. Build & Run

### Linux (Ubuntu / Debian)
```bash
sudo apt update
sudo apt install -y g++ cmake git pkg-config libmariadb-dev libmariadb-dev-compat mariadb-server
sudo systemctl start mariadb
sudo mysql -e "ALTER USER 'root'@'localhost' IDENTIFIED VIA mysql_native_password USING PASSWORD(''); FLUSH PRIVILEGES;"
cmake -B build
cmake --build build -j$(nproc)
./build/campus_loan
```
*(If using XAMPP on Linux and you see a `/run/mysqld/mysqld.sock` error, symlink XAMPP's socket: `sudo mkdir -p /run/mysqld && sudo ln -sf /opt/lampp/var/mysql/mysql.sock /run/mysqld/mysqld.sock`.)*

### macOS (Homebrew)
```bash
brew install cmake pkg-config mariadb-connector-c mariadb
brew services start mariadb
cmake -B build
cmake --build build -j$(sysctl -n hw.ncpu)
./build/campus_loan
```

### Windows (MSYS2 / MinGW64)
1. Install [MSYS2](https://www.msys2.org/) and open the **MSYS2 MinGW 64-bit** terminal.
2. Install dependencies and build:
   ```bash
   pacman -S --needed mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake mingw-w64-x86_64-pkgconf mingw-w64-x86_64-libmariadbclient
   cmake -B build -G "MinGW Makefiles"
   cmake --build build -j$NUMBER_OF_PROCESSORS
   ./build/campus_loan.exe
   ```

## Configuration
The app connects to `localhost` as `root` with an empty password on `CampusLoanDB` (see `DbConfig` in `src/main.cpp`).
