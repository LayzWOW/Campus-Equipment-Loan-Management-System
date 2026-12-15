DROP DATABASE IF EXISTS CampusLoanDB;
CREATE DATABASE CampusLoanDB;
USE CampusLoanDB;

CREATE TABLE BORROWER (
    BorrowerID VARCHAR(10) PRIMARY KEY,
    BorrowerName VARCHAR(100) NOT NULL,
    BorrowerEmail VARCHAR(100) NOT NULL UNIQUE,
    BorrowerPhone VARCHAR(20) NOT NULL,
    BorrowerType ENUM('Student', 'Staff') NOT NULL
);

CREATE TABLE STUDENT (
    BorrowerID VARCHAR(10) PRIMARY KEY,
    Programme VARCHAR(50) NOT NULL,
    StudyYear INT NOT NULL,
    CONSTRAINT fk_student_borrower
    FOREIGN KEY (BorrowerID) REFERENCES BORROWER(BorrowerID)
    ON DELETE CASCADE ON UPDATE CASCADE
);

CREATE TABLE STAFF (
    BorrowerID VARCHAR(10) PRIMARY KEY,
    Department VARCHAR(50) NOT NULL,
    OfficeExtension VARCHAR(10) NOT NULL,
    CONSTRAINT fk_staff_borrower
    FOREIGN KEY (BorrowerID) REFERENCES BORROWER(BorrowerID)
    ON DELETE CASCADE ON UPDATE CASCADE
);

CREATE TABLE OFFICER (
    OfficerID VARCHAR(10) PRIMARY KEY,
    OfficerName VARCHAR(100) NOT NULL,
    OfficerEmail VARCHAR(100) NOT NULL UNIQUE
);

CREATE TABLE EQUIPMENT_TYPE (
    TypeID VARCHAR(10) PRIMARY KEY,
    TypeName VARCHAR(50) NOT NULL UNIQUE,
    StandardLoanDays INT NOT NULL CHECK (StandardLoanDays > 0)
);

CREATE TABLE EQUIPMENT (
    EquipmentID VARCHAR(10) PRIMARY KEY,
    SerialNumber VARCHAR(50) NOT NULL UNIQUE,
    Model VARCHAR(500) NOT NULL,
    ConditionStatus VARCHAR(20) NOT NULL,
    AvailabilityStatus ENUM('Available', 'On Loan') NOT NULL DEFAULT 'Available',
    TypeID VARCHAR(10) NOT NULL,
    CONSTRAINT fk_equipment_type
    FOREIGN KEY (TypeID) REFERENCES EQUIPMENT_TYPE(TypeID)
    ON DELETE RESTRICT ON UPDATE CASCADE
);

CREATE TABLE Equipment_Hist (
    HistID INT AUTO_INCREMENT PRIMARY KEY,
    EquipmentID VARCHAR(10) NOT NULL,
    OldConditionStatus VARCHAR(20) NOT NULL,
    ChangedAt DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
    CONSTRAINT fk_eq_hist_equipment
    FOREIGN KEY (EquipmentID) REFERENCES EQUIPMENT(EquipmentID)
    ON DELETE CASCADE ON UPDATE CASCADE
);

CREATE TABLE LOAN (
    LoanID VARCHAR(10) PRIMARY KEY,
    LoanDate DATE NOT NULL,
    BorrowerID VARCHAR(10) NOT NULL,
    OfficerID VARCHAR(10) NOT NULL,
    CONSTRAINT fk_loan_borrower
    FOREIGN KEY (BorrowerID) REFERENCES BORROWER(BorrowerID)
    ON DELETE RESTRICT ON UPDATE CASCADE,
    CONSTRAINT fk_loan_officer
    FOREIGN KEY (OfficerID) REFERENCES OFFICER(OfficerID)
    ON DELETE RESTRICT ON UPDATE CASCADE
);

CREATE TABLE LOAN_ITEM (
    LoanID VARCHAR(10) NOT NULL,
    EquipmentID VARCHAR(10) NOT NULL,
    DueDate DATE NOT NULL,
    ReturnDate DATE NULL,
    ReturnCondition VARCHAR(50) NULL,
    PRIMARY KEY (LoanID, EquipmentID),
    CONSTRAINT fk_loan_item_loan
    FOREIGN KEY (LoanID) REFERENCES LOAN(LoanID)
    ON DELETE CASCADE ON UPDATE CASCADE,
    CONSTRAINT fk_loan_item_equipment
    FOREIGN KEY (EquipmentID) REFERENCES EQUIPMENT(EquipmentID)
    ON DELETE RESTRICT ON UPDATE CASCADE
);

CREATE INDEX idx_loan_loandate ON LOAN(LoanDate);
CREATE INDEX idx_loan_item_status ON LOAN_ITEM(ReturnDate, DueDate);
CREATE INDEX idx_equipment_avail ON EQUIPMENT(AvailabilityStatus);

DELIMITER //
CREATE TRIGGER trg_equipment_condition_hist
BEFORE UPDATE ON EQUIPMENT
FOR EACH ROW
    BEGIN
        IF NOT (OLD.ConditionStatus <=> NEW.ConditionStatus) THEN
            INSERT INTO Equipment_Hist (EquipmentID, OldConditionStatus, ChangedAt)
            VALUES (OLD.EquipmentID, OLD.ConditionStatus, NOW());
        END IF;
    END //
    DELIMITER ;

    -- Borrowers (Students & Staff)
    INSERT INTO BORROWER VALUES
    ('B001', 'Aiman Hakim', 'aiman@siswa.unimas.my', '012-3001101', 'Student'),
    ('B002', 'Nurul Syafiqah', 'syafiqah@siswa.unimas.my', '013-3001102', 'Student'),
    ('B003', 'Kelvin Tan', 'kelvin@siswa.unimas.my', '014-3001103', 'Student'),
    ('B004', 'Farah Adriana', 'farah@siswa.unimas.my', '019-3001104', 'Student'),
    ('B005', 'Daniel Raj', 'daniel@siswa.unimas.my', '011-3001105', 'Student'),
    ('B006', 'Dr. Hafizuddin', 'hafiz@unimas.my', '016-3002201', 'Staff'),
    ('B007', 'Puan Salmah', 'salmah@unimas.my', '017-3002202', 'Staff'),
    ('B008', 'Encik Roslan', 'roslan@unimas.my', '018-3002203', 'Staff'),
    ('B009', 'Dr. Mei Ling', 'meiling@unimas.my', '012-3002204', 'Staff'),
    ('B010', 'Encik Zulkifli', 'zulkifli@unimas.my', '013-3002205', 'Staff');

    INSERT INTO STUDENT VALUES
    ('B001', 'Computer Science', 2),
    ('B002', 'Software Engineering', 3),
    ('B003', 'Network Computing', 2),
    ('B004', 'Data Science', 1),
    ('B005', 'Multimedia Computing', 4);

    INSERT INTO STAFF VALUES
    ('B006', 'FCSIT', '4102'),
    ('B007', 'Faculty of Engineering', '5210'),
    ('B008', 'Campus IT Centre', '1108'),
    ('B009', 'Faculty of Cognitive Sciences', '3304'),
    ('B010', 'Resource Centre Admin', '1055');

    -- Officers
    INSERT INTO OFFICER VALUES
    ('OFF01', 'Encik Razak', 'razak@unimas.my'),
    ('OFF02', 'Puan Aishah', 'aishah@unimas.my'),
    ('OFF03', 'Encik Chong', 'chong@unimas.my'),
    ('OFF04', 'Cik Mira', 'mira@unimas.my'),
    ('OFF05', 'Encik Hakim', 'hakim@unimas.my');

    -- Equipment Types
    INSERT INTO EQUIPMENT_TYPE VALUES
    ('T01', 'Laptop', 7),
    ('T02', 'Projector', 3),
    ('T03', 'DSLR Camera', 5),
    ('T04', 'Tablet', 7),
    ('T05', 'Portable Speaker', 2),
    ('T06', 'Tripod & Mic Kit', 4);

    -- Equipment Items (mix of Available and On Loan)
    INSERT INTO EQUIPMENT VALUES
    ('EQ01', 'SN-LAP-101', 'Lenovo ThinkPad T14', 'Good', 'Available', 'T01'),
    ('EQ02', 'SN-LAP-102', 'ASUS VivoBook Pro 15', 'Good', 'On Loan', 'T01'),
    ('EQ03', 'SN-LAP-103', 'Dell Latitude 5440', 'Fair', 'On Loan', 'T01'),
    ('EQ04', 'SN-PRJ-201', 'Epson EB-X51', 'Good', 'Available', 'T02'),
    ('EQ05', 'SN-PRJ-202', 'BenQ MW560', 'Good', 'Available', 'T02'),
    ('EQ06', 'SN-CAM-301', 'Canon EOS 90D', 'Good', 'On Loan', 'T03'),
    ('EQ07', 'SN-CAM-302', 'Sony Alpha a6400', 'Fair', 'Available', 'T03'),
    ('EQ08', 'SN-TAB-401', 'Samsung Galaxy Tab S9', 'Good', 'Available', 'T04'),
    ('EQ09', 'SN-SPK-501', 'JBL EON ONE Compact', 'Good', 'On Loan', 'T05'),
    ('EQ10', 'SN-KIT-601', 'Manfrotto + Rode Wireless', 'Good', 'Available', 'T06');

    -- Loans across Q1, Q2, Q3, Q4 2026
    INSERT INTO LOAN VALUES
    ('L001', '2026-02-14', 'B001', 'OFF01'), -- Q1
    ('L002', '2026-05-10', 'B006', 'OFF02'), -- Q2
    ('L003', '2026-08-22', 'B002', 'OFF03'), -- Q3
    ('L004', '2026-11-18', 'B003', 'OFF01'), -- Q4 (overdue items)
    ('L005', '2026-12-03', 'B007', 'OFF04'), -- Q4 (partial return: EQ04 returned, EQ03 still out)
    ('L006', '2026-12-11', 'B004', 'OFF02'); -- Q4 (active loan: EQ06)

    -- Loan Items (completed loans, overdue unreturned items, and partial return in L005)
    INSERT INTO LOAN_ITEM VALUES
    ('L001', 'EQ01', '2026-02-21', '2026-02-20', 'Good'),
    ('L002', 'EQ04', '2026-05-13', '2026-05-13', 'Good'),
    ('L003', 'EQ06', '2026-08-27', '2026-08-28', 'Fair'),
    ('L004', 'EQ02', '2026-11-25', NULL, NULL), -- Overdue (due Nov 25, not returned)
    ('L004', 'EQ09', '2026-11-20', NULL, NULL), -- Overdue (due Nov 20, not returned)
    ('L005', 'EQ04', '2026-12-06', '2026-12-05', 'Good'), -- Returned part of multi-item loan
    ('L005', 'EQ03', '2026-12-10', NULL, NULL), -- Still out on L005 (overdue)
    ('L006', 'EQ06', '2026-12-16', NULL, NULL); -- Active loan (not overdue yet)
