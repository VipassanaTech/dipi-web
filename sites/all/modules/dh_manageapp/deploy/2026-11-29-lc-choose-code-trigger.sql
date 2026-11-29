-- Choose-teacher link (29 Nov 2026): the student's one-time code (dh_applicant_lc.al_choose_auth) must work only while
-- the application waits at the centre in R-ATTransfer. Before, the code stayed saved after the application moved on, so
-- an old link could work again if the application came back to R-ATTransfer without a new code (for example at a centre
-- with no "Recommending AT Returned" letter). This trigger deletes the code the moment the application leaves
-- R-ATTransfer, whatever changes the status (DIPI pages, the app, the email pages, scripts). A new return makes a new
-- code and sends a new letter, as before. Test: tests/test-lc-choose-code.php.
-- A new trigger of its own, after the existing status-log trigger dh_applicant_au (that one is not changed).
--
-- Apply (local, then prod with the owner's OK), from the shell:
--   sudo mysql --init-command="SET SESSION lock_wait_timeout = 5" dipi < sites/all/modules/dh_manageapp/deploy/2026-11-29-lc-choose-code-trigger.sql
-- Undo:
--   DROP TRIGGER IF EXISTS dh_applicant_au_choose;

DROP TRIGGER IF EXISTS dh_applicant_au_choose;
DELIMITER //
CREATE TRIGGER dh_applicant_au_choose AFTER UPDATE ON dh_applicant FOR EACH ROW FOLLOWS dh_applicant_au
BEGIN
  IF old.a_status = 'R-ATTransfer' AND NOT (new.a_status <=> 'R-ATTransfer') THEN
    UPDATE dh_applicant_lc SET al_choose_auth = NULL WHERE al_applicant = new.a_id AND al_choose_auth IS NOT NULL;
  END IF;
END//
DELIMITER ;
