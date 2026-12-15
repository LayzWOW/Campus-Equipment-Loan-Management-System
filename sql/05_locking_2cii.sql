-- 2(c)(ii): Two-Session Row-Level Locking Script (run across Session 1 & Session 2)

-- [Session 1] Step 1-2: Start transaction and lock EQ08

START TRANSACTION;
SELECT EquipmentID, AvailabilityStatus FROM EQUIPMENT WHERE EquipmentID = 'EQ08' FOR UPDATE;


-- [Session 2] Step 3-4: Start transaction and request lock (blocks until Session 1 commits)
-- START TRANSACTION;
-- SET SESSION innodb_lock_wait_timeout = 300;
-- SELECT EquipmentID, AvailabilityStatus FROM EQUIPMENT WHERE EquipmentID = 'EQ08' FOR UPDATE;

-- [Session 1] Step 5-6: Issue EQ08 to B001 (L009) and commit
INSERT INTO LOAN VALUES ('L009', CURDATE(), 'B001', 'OFF01');
INSERT INTO LOAN_ITEM VALUES ('L009', 'EQ08', DATE_ADD(CURDATE(), INTERVAL 7 DAY), NULL, NULL);
UPDATE EQUIPMENT SET AvailabilityStatus = 'On Loan' WHERE EquipmentID = 'EQ08';
COMMIT;

-- [Session 2] Step 7-8: Unblocks showing 'On Loan' -> reject & rollback
-- ROLLBACK;

-- [Verify] Step 9: Confirm EQ08 has only one active loan
SELECT l.LoanID, l.BorrowerID, li.EquipmentID, li.DueDate, li.ReturnDate
FROM LOAN l
JOIN LOAN_ITEM li ON l.LoanID = li.LoanID
WHERE li.EquipmentID = 'EQ08' AND li.ReturnDate IS NULL;
