CREATE TABLE Equipment_Hist (
    HistID INT AUTO_INCREMENT PRIMARY KEY,
    EquipmentID VARCHAR(10) NOT NULL,
    OldConditionStatus VARCHAR(20) NOT NULL,
    ChangedAt DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
    CONSTRAINT fk_eq_hist_equipment
        FOREIGN KEY (EquipmentID) REFERENCES EQUIPMENT(EquipmentID)
        ON DELETE CASCADE
        ON UPDATE CASCADE
);

DELIMITER //

CREATE TRIGGER trg_equipment_condition_hist
BEFORE UPDATE ON EQUIPMENT
FOR EACH ROW
BEGIN
    IF NOT (OLD.ConditionStatus <=> NEW.ConditionStatus) THEN
        INSERT INTO Equipment_Hist (
            EquipmentID,
            OldConditionStatus,
            ChangedAt
        )
        VALUES (
            OLD.EquipmentID,
            OLD.ConditionStatus,
            NOW()
        );
    END IF;
END //
DELIMITER ;

-- Update condition status to trigger history logging
UPDATE EQUIPMENT
SET ConditionStatus = 'Fair'
WHERE EquipmentID = 'EQ01';
-- View recorded history
SELECT HistID, EquipmentID, OldConditionStatus, ChangedAt
FROM Equipment_Hist;
