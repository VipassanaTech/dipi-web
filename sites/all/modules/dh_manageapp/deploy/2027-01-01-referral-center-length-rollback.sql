-- Undo of 2027-01-01-referral-center-length.sql: Referral Center back to 50 letters (as on prod before 1 Jan 2027).
-- WARNING: this brings the fault back (a Referral Center over 50 letters makes the save fail). It also refuses to run
-- while any saved referral has a Referral Center longer than 50 letters; check first:
--   sudo mysql dipi -e "select r_id, char_length(r_course_center) from dh_referral where char_length(r_course_center) > 50"
--   sudo mysql --init-command="SET SESSION lock_wait_timeout = 5" dipi < sites/all/modules/dh_manageapp/deploy/2027-01-01-referral-center-length-rollback.sql

ALTER TABLE dh_referral MODIFY r_course_center varchar(50) CHARACTER SET utf8mb4 COLLATE utf8mb4_general_ci DEFAULT NULL;
