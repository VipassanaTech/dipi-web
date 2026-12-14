-- Course names with any letter (14 Dec 2026). The function course_name() builds dh_course.c_name on every course save
-- (triggers bi_dh_course and bu_dh_course): "<centre name> / <course title, or the type> / <year> / <dates>".
-- It returned latin1, so a centre name or a course title with a letter outside latin1 (ṭ, ā, Hindi, Gujarati...) made
-- every save of that course fail (error 1366): the AT Portal course list broke for all teachers, new applications at that
-- centre were left with no status, and such a centre could not create a course.
-- Now: the same function returning utf8mb4, with room for 255 letters (the c_name column size). The title is cut to its
-- first 70 letters inside the function: the same names as before, whatever sql_mode the calling trigger has (on prod the
-- triggers are not strict and the old varchar(70) parameter cut it quietly; a strict trigger refused a longer title).
-- Nothing else changes. Test: tests/test-course-name-charset.php.
--
-- Apply (local, then prod with the owner's OK), from the Drupal root:
--   sudo mysql --init-command="SET SESSION lock_wait_timeout = 5" dipi < sites/all/modules/dh_manageapp/deploy/2026-12-14-course-name-utf8mb4.sql
-- Before applying on prod, save the old one: sudo mysql dipi -e "SHOW CREATE FUNCTION course_name\G" > <backup dir>/course_name-before.txt
-- Undo: deploy/2026-12-14-course-name-utf8mb4-rollback.sql (or the saved copy).
-- CREATE OR REPLACE: no moment without the function, so no course save fails while this runs.

SET NAMES utf8mb4 COLLATE utf8mb4_unicode_ci;
SET SESSION sql_mode = 'STRICT_TRANS_TABLES,ERROR_FOR_DIVISION_BY_ZERO,NO_AUTO_CREATE_USER,NO_ENGINE_SUBSTITUTION';
DELIMITER //
CREATE OR REPLACE FUNCTION `course_name`(`course_type` BIGINT, `center` BIGINT, `c_start` DATE, `c_end` DATE, `description` MEDIUMTEXT CHARSET utf8mb4) RETURNS varchar(255) CHARSET utf8mb4
    DETERMINISTIC
BEGIN
    DECLARE name varchar(150);
    SELECT REPLACE(td_val1,' Course','') INTO @course_type_str FROM dh_type_detail  WHERE td_type='COURSE-TYPE' and td_id= course_type;
    select c_name INTO @center_str FROM dh_center where c_id=center ;

    IF description <> '' THEN
       SET @course_type_str = LEFT(description, 70);
    END IF;


     SET @name = CONCAT(@center_str, ' / ', @course_type_str, ' / ', DATE_FORMAT(c_start, '%Y'), ' / ', DATE_FORMAT(c_start, '%D-%b'), ' to ', DATE_FORMAT(c_end, '%D-%b')) ;
 RETURN @name;
END//
DELIMITER ;
