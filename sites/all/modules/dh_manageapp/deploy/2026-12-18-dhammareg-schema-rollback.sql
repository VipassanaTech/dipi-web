-- Undo of 2026-12-18-dhammareg-schema.sql. Run ONLY after every DhammaReg batch is undone. First check these all give 0:
--   select count(*) from dh_course where from_migration = 'DhammaReg';
--   select count(*) from dh_student where from_migration_script = 'DhammaReg';
--   select count(*) from dh_applicant where a_source = 'DhammaReg';
-- Removing an enum value copies the table (dh_student is big): run at a quiet hour.
-- Drupal forces a strict session sql_mode; dh_student.s_updated has a zero-date default, so any MODIFY on dh_student fails 1067.
-- The session mode keeps STRICT_TRANS_TABLES and drops only NO_ZERO_DATE / NO_ZERO_IN_DATE (what the 1067 needs); restored at the end.
SET @dreg_mode = @@SESSION.sql_mode;
SET SESSION sql_mode = 'STRICT_TRANS_TABLES,NO_ENGINE_SUBSTITUTION';
-- Even an INSTANT ALTER needs an exclusive metadata lock. Without a short wait, a long query on dh_course / dh_student would make
-- every later query queue behind the ALTER. With 10 seconds the ALTER gives up instead (nothing changes; run it again at a quiet moment). Restored at the end.
SET @dreg_lwt = @@SESSION.lock_wait_timeout;
SET SESSION lock_wait_timeout = 10;
DELETE FROM dh_type_detail WHERE td_key = 'APPLICATION-MODE' AND td_val1 = 'DhammaReg';
DROP TABLE IF EXISTS dh_import_log;
ALTER TABLE dh_student MODIFY from_migration_script enum('Yes','No') NULL DEFAULT 'No';
ALTER TABLE dh_course MODIFY from_migration enum('Yes','No') NULL DEFAULT 'No';
SET SESSION lock_wait_timeout = @dreg_lwt;
SET SESSION sql_mode = @dreg_mode;
