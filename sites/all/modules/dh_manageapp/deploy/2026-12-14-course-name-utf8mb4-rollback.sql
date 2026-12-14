-- Undo of 2026-12-14-course-name-utf8mb4.sql: course_name() as it was on prod before 14 Dec 2026 (returns latin1, title
-- parameter varchar(70) utf8mb4). WARNING: this brings the fault back (any centre name or title with a letter outside
-- latin1 stops that course from saving). On prod prefer the copy saved at deploy time (SHOW CREATE FUNCTION output).
--   sudo mysql --init-command="SET SESSION lock_wait_timeout = 5" dipi < sites/all/modules/dh_manageapp/deploy/2026-12-14-course-name-utf8mb4-rollback.sql

SET NAMES utf8mb4 COLLATE utf8mb4_unicode_ci;
SET SESSION sql_mode = 'STRICT_TRANS_TABLES,ERROR_FOR_DIVISION_BY_ZERO,NO_AUTO_CREATE_USER,NO_ENGINE_SUBSTITUTION';
DELIMITER //
CREATE OR REPLACE FUNCTION `course_name`(`course_type` BIGINT, `center` BIGINT, `c_start` DATE, `c_end` DATE, `description` VARCHAR(70) CHARSET utf8mb4) RETURNS varchar(150) CHARSET latin1
    DETERMINISTIC
BEGIN
    DECLARE name varchar(150);
    SELECT REPLACE(td_val1,' Course','') INTO @course_type_str FROM dh_type_detail  WHERE td_type='COURSE-TYPE' and td_id= course_type;
    select c_name INTO @center_str FROM dh_center where c_id=center ;

    IF description <> '' THEN
       SET @course_type_str = description;
    END IF;


     SET @name = CONCAT(@center_str, ' / ', @course_type_str, ' / ', DATE_FORMAT(c_start, '%Y'), ' / ', DATE_FORMAT(c_start, '%D-%b'), ' to ', DATE_FORMAT(c_end, '%D-%b')) ;
 RETURN @name;
END//
DELIMITER ;
