-- AT app login code (23 Dec 2026): remembered phones of the AT app ('app') and remembered browsers ('web') are kept apart,
-- so an app device token never works as the website's DIPIDEV cookie, and a browser cookie never works as an app token.
-- Existing rows are browsers ('web'). Run BEFORE the code that reads ld_kind (inc/login-code.inc).
ALTER TABLE dh_login_device ADD COLUMN IF NOT EXISTS ld_kind varchar(8) NOT NULL DEFAULT 'web' AFTER ld_uid;
