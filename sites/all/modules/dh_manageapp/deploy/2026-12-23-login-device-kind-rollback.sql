-- Undo of 2026-12-23-login-device-kind.sql. Run only AFTER the code that reads ld_kind is reverted.
ALTER TABLE dh_login_device DROP COLUMN IF EXISTS ld_kind;
