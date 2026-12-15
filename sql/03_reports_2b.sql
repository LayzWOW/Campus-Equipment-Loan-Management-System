-- 2(b)(i): All registered borrowers grouped by borrower type

SELECT b.BorrowerType,
       b.BorrowerID,
       b.BorrowerName,
       COUNT(DISTINCT l.LoanID) AS TotalLoans,
       COUNT(DISTINCT CASE WHEN li.ReturnDate IS NULL AND li.LoanID IS NOT NULL THEN l.LoanID END) AS ActiveLoans,
       COUNT(CASE WHEN li.ReturnDate IS NULL AND li.EquipmentID IS NOT NULL THEN 1 END) AS ItemsCurrentlyBorrowed
FROM BORROWER b
LEFT JOIN LOAN l ON b.BorrowerID = l.BorrowerID
LEFT JOIN LOAN_ITEM li ON l.LoanID = li.LoanID
GROUP BY b.BorrowerType, b.BorrowerID, b.BorrowerName
ORDER BY b.BorrowerType, b.BorrowerID;

-- 2(b)(ii): All equipment items with details and availability status

SELECT e.EquipmentID,
       e.Model,
       t.TypeName AS EquipmentType,
       e.ConditionStatus AS CurrentCondition,
       t.StandardLoanDays,
       e.AvailabilityStatus
FROM EQUIPMENT e
JOIN EQUIPMENT_TYPE t ON e.TypeID = t.TypeID
ORDER BY e.EquipmentID;

-- 2(b)(iii): All loan records with processing officer and per-item return details

SELECT l.LoanID,
       l.LoanDate,
       b.BorrowerName,
       o.OfficerName AS ProcessingOfficer,
       e.EquipmentID,
       e.Model,
       li.DueDate,
       COALESCE(CAST(li.ReturnDate AS CHAR), 'Not Returned') AS ReturnDate,
       COALESCE(li.ReturnCondition, '-') AS ReturnCondition
FROM LOAN l
JOIN BORROWER b ON l.BorrowerID = b.BorrowerID
JOIN OFFICER o ON l.OfficerID = o.OfficerID
JOIN LOAN_ITEM li ON l.LoanID = li.LoanID
JOIN EQUIPMENT e ON li.EquipmentID = e.EquipmentID
ORDER BY l.LoanDate DESC, l.LoanID, e.EquipmentID;

-- 2(b)(iv): All overdue equipment items

SELECT l.LoanID,
       b.BorrowerName,
       b.BorrowerEmail,
       b.BorrowerPhone,
       e.EquipmentID,
       e.Model,
       li.DueDate,
       DATEDIFF(CURDATE(), li.DueDate) AS DaysOverdue
FROM LOAN l
JOIN BORROWER b ON l.BorrowerID = b.BorrowerID
JOIN LOAN_ITEM li ON l.LoanID = li.LoanID
JOIN EQUIPMENT e ON li.EquipmentID = e.EquipmentID
WHERE li.ReturnDate IS NULL
  AND li.DueDate < CURDATE()
ORDER BY DaysOverdue DESC, l.LoanID;

-- 2(b)(v): Quarterly and annual loans within a selected range

SET @start_date = '2026-01-01';
SET @end_date   = '2026-12-31';

SELECT YEAR(l.LoanDate) AS LoanYear,
       CONCAT('Q', QUARTER(l.LoanDate)) AS LoanQuarter,
       t.TypeName AS EquipmentType,
       b.BorrowerType,
       COUNT(DISTINCT l.LoanID) AS TotalLoans,
       COUNT(li.EquipmentID) AS TotalItemsIssued
FROM LOAN l
JOIN BORROWER b ON l.BorrowerID = b.BorrowerID
JOIN LOAN_ITEM li ON l.LoanID = li.LoanID
JOIN EQUIPMENT e ON li.EquipmentID = e.EquipmentID
JOIN EQUIPMENT_TYPE t ON e.TypeID = t.TypeID
WHERE l.LoanDate BETWEEN @start_date AND @end_date
GROUP BY YEAR(l.LoanDate), QUARTER(l.LoanDate), t.TypeName, b.BorrowerType
ORDER BY LoanYear, QUARTER(l.LoanDate), EquipmentType, b.BorrowerType;

SELECT YEAR(l.LoanDate) AS LoanYear,
       t.TypeName AS EquipmentType,
       b.BorrowerType,
       COUNT(DISTINCT l.LoanID) AS TotalLoans,
       COUNT(li.EquipmentID) AS TotalItemsIssued
FROM LOAN l
JOIN BORROWER b ON l.BorrowerID = b.BorrowerID
JOIN LOAN_ITEM li ON l.LoanID = li.LoanID
JOIN EQUIPMENT e ON li.EquipmentID = e.EquipmentID
JOIN EQUIPMENT_TYPE t ON e.TypeID = t.TypeID
WHERE l.LoanDate BETWEEN @start_date AND @end_date
GROUP BY YEAR(l.LoanDate), t.TypeName, b.BorrowerType
ORDER BY LoanYear, EquipmentType, b.BorrowerType;
