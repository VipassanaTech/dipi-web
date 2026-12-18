-- DhammaReg import (design approved 18 Dec 2026): the DhammaReg mark, the import log, the Application Mode row.
-- Applying an enum value at the END of the list is instant on MariaDB 10.3+ (no table copy). If MariaDB refuses
-- ALGORITHM=INSTANT, STOP: never drop the clause (dh_student is millions of rows).
-- Undo: 2026-12-18-dhammareg-schema-rollback.sql
-- Drupal forces a strict session sql_mode; dh_student.s_updated has a zero-date default, so any MODIFY on dh_student fails 1067.
-- The session mode keeps STRICT_TRANS_TABLES and drops only NO_ZERO_DATE / NO_ZERO_IN_DATE (what the 1067 needs); restored at the end.
SET @dreg_mode = @@SESSION.sql_mode;
SET SESSION sql_mode = 'STRICT_TRANS_TABLES,NO_ENGINE_SUBSTITUTION';
-- Even an INSTANT ALTER needs an exclusive metadata lock. Without a short wait, a long query on dh_course / dh_student would make
-- every later query queue behind the ALTER. With 10 seconds the ALTER gives up instead (nothing changes; run it again at a quiet moment). Restored at the end.
SET @dreg_lwt = @@SESSION.lock_wait_timeout;
SET SESSION lock_wait_timeout = 10;
ALTER TABLE dh_course MODIFY from_migration enum('Yes','No','DhammaReg') NULL DEFAULT 'No', ALGORITHM=INSTANT;
ALTER TABLE dh_student MODIFY from_migration_script enum('Yes','No','DhammaReg') NULL DEFAULT 'No', ALGORITHM=INSTANT;
CREATE TABLE IF NOT EXISTS dh_import_log (
  il_id bigint NOT NULL AUTO_INCREMENT,
  il_source varchar(30) NOT NULL,
  il_batch varchar(40) NOT NULL,
  il_table varchar(40) NOT NULL,
  il_row bigint NOT NULL,
  il_key varchar(150) NOT NULL,
  il_created datetime NOT NULL,
  PRIMARY KEY (il_id),
  UNIQUE KEY il_source_key (il_source, il_table, il_key),
  KEY il_batch (il_batch),
  KEY il_table_row (il_table, il_row)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
INSERT INTO dh_type_detail (td_type, td_key, td_val1, td_val2, td_val3, td_val4, td_active)
  SELECT 'Application Form', 'APPLICATION-MODE', 'DhammaReg', '0', 'DhammaReg (old system)', '', 1 FROM DUAL
  WHERE NOT EXISTS (SELECT 1 FROM dh_type_detail WHERE td_key = 'APPLICATION-MODE' AND td_val1 = 'DhammaReg');
SET SESSION lock_wait_timeout = @dreg_lwt;
SET SESSION sql_mode = @dreg_mode;
