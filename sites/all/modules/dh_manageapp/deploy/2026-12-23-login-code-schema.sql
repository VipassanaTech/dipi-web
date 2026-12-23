-- ============================================================================
-- Login code for new devices (23 Dec 2026): computers and phones a person has
-- confirmed with the emailed login code. One row per person + device; the
-- device keeps a random cookie and only its sha256 is stored here, so a copy of
-- this table cannot be turned back into a working cookie.
-- Run once BEFORE the new code. Re-runnable (IF NOT EXISTS).
-- ============================================================================
CREATE TABLE IF NOT EXISTS dh_login_device (
  ld_id bigint unsigned NOT NULL AUTO_INCREMENT,
  ld_uid int unsigned NOT NULL,
  ld_token_hash char(64) NOT NULL,
  ld_created int NOT NULL,
  ld_last_used int NOT NULL,
  ld_expires int NOT NULL,
  ld_ip varchar(45) NOT NULL DEFAULT '',
  ld_agent varchar(255) NOT NULL DEFAULT '',
  PRIMARY KEY (ld_id),
  KEY ld_uid_token (ld_uid, ld_token_hash),
  KEY ld_expires (ld_expires)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
