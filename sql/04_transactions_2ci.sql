-- ============================================================
-- 2(c)(i) PART A: Successful COMMIT (EQ05, EQ07 are Available)
-- ============================================================

SELECT 'PART A: BEFORE COMMIT' AS Stage;
SELECT EquipmentID, AvailabilityStatus FROM EQUIPMENT WHERE EquipmentID IN ('EQ05', 'EQ07');

START TRANSACTION;

INSERT INTO LOAN (LoanID, LoanDate, BorrowerID, OfficerID)
VALUES ('L007', CURDATE(), 'B005', 'OFF05');

SELECT EquipmentID, AvailabilityStatus
FROM EQUIPMENT
WHERE EquipmentID IN ('EQ05', 'EQ07')
FOR UPDATE;

INSERT INTO LOAN_ITEM (LoanID, EquipmentID, DueDate, ReturnDate, ReturnCondition)
VALUES
    ('L007', 'EQ05', DATE_ADD(CURDATE(), INTERVAL 3 DAY), NULL, NULL),
    ('L007', 'EQ07', DATE_ADD(CURDATE(), INTERVAL 5 DAY), NULL, NULL);

UPDATE EQUIPMENT
SET AvailabilityStatus = 'On Loan'
WHERE EquipmentID IN ('EQ05', 'EQ07');

COMMIT;

SELECT 'PART A: AFTER COMMIT (L007 & EQ05/EQ07 persisted)' AS Stage;
SELECT * FROM LOAN WHERE LoanID = 'L007';
SELECT * FROM LOAN_ITEM WHERE LoanID = 'L007';
SELECT EquipmentID, AvailabilityStatus FROM EQUIPMENT WHERE EquipmentID IN ('EQ05', 'EQ07');

-- ============================================================
-- 2(c)(i) PART B: Failed Loan & ROLLBACK (EQ08 Available, EQ02 On Loan)
-- ============================================================

SELECT 'PART B: ATTEMPT L008 WITH EQ08 (Available) + EQ02 (On Loan)' AS Stage;

START TRANSACTION;

INSERT INTO LOAN (LoanID, LoanDate, BorrowerID, OfficerID)
VALUES ('L008', CURDATE(), 'B008', 'OFF01');

SELECT EquipmentID, AvailabilityStatus FROM EQUIPMENT WHERE EquipmentID = 'EQ08' FOR UPDATE;

INSERT INTO LOAN_ITEM (LoanID, EquipmentID, DueDate, ReturnDate, ReturnCondition)
VALUES ('L008', 'EQ08', DATE_ADD(CURDATE(), INTERVAL 7 DAY), NULL, NULL);

UPDATE EQUIPMENT SET AvailabilityStatus = 'On Loan' WHERE EquipmentID = 'EQ08';

-- Second item EQ02 is already 'On Loan' -> transaction must fail and roll back
SELECT EquipmentID, AvailabilityStatus FROM EQUIPMENT WHERE EquipmentID = 'EQ02' FOR UPDATE;

ROLLBACK;

SELECT 'PART B: AFTER ROLLBACK (L008 removed, EQ08 still Available)' AS Stage;
SELECT * FROM LOAN WHERE LoanID = 'L008';
SELECT * FROM LOAN_ITEM WHERE LoanID = 'L008';
SELECT EquipmentID, AvailabilityStatus FROM EQUIPMENT WHERE EquipmentID IN ('EQ08', 'EQ02');
