-- Referral Center text (1 Jan 2027). dh_referral.r_course_center ("Referral Center" on the referral form) held only 50
-- letters, but the form allows 200 and, for a referral added from an application, fills in the full centre name.
-- "Dhamma Siddhapuri Vipassana Meditation Center Solapur" is 53 letters, so every such save failed with a database error
-- and the page broke with no message (prod: 34 failures since 3 Nov 2026; 2 other centre names are over 50 letters).
-- Now: 200 letters, the same as the form. Nothing else changes (same character set, still optional, no index on it).
-- Test: tests/test-referral-center-length.php.
--
-- Apply (local, then prod with the owner's OK), from the Drupal root:
--   sudo mysql --init-command="SET SESSION lock_wait_timeout = 5" dipi < sites/all/modules/dh_manageapp/deploy/2027-01-01-referral-center-length.sql
-- Before applying on prod, save the old table layout: sudo mysql dipi -e "SHOW CREATE TABLE dh_referral\G" > <backup dir>/dh_referral-before.txt
-- The table is small (about 2,900 rows, 2 MB): the change takes a moment. lock_wait_timeout = 5 makes it give up rather
-- than wait behind a busy referral page.
-- Undo: deploy/2027-01-01-referral-center-length-rollback.sql.

ALTER TABLE dh_referral MODIFY r_course_center varchar(200) CHARACTER SET utf8mb4 COLLATE utf8mb4_general_ci DEFAULT NULL;
