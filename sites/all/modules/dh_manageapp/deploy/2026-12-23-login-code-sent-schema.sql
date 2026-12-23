-- ============================================================================
-- Login code: codes emailed in the last 15 minutes (23 Dec 2026). A person who
-- logs in again, or presses "Send a new code", before the first email arrives
-- can type the code from any of the last 3 emails. Only a keyed hash of each
-- code is stored (never the code). Rows end after 15 minutes, and all rows of
-- an account are removed as soon as one of its codes is used.
-- Run once BEFORE the new code. Re-runnable (IF NOT EXISTS).
-- ============================================================================
CREATE TABLE IF NOT EXISTS dh_login_code_sent (
  lcs_id bigint unsigned NOT NULL AUTO_INCREMENT,
  lcs_uid int unsigned NOT NULL,
  lcs_hash char(64) NOT NULL,
  lcs_expires int NOT NULL,
  PRIMARY KEY (lcs_id),
  KEY lcs_uid (lcs_uid, lcs_expires),
  KEY lcs_expires (lcs_expires)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
