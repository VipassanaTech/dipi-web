-- Undo 2026-12-23-login-code-schema.sql. First switch the feature off
-- (variable dh_login_code_enabled = 0) or put the old code back.
-- Everyone's remembered devices are forgotten: they get a code at next login.
DROP TABLE IF EXISTS dh_login_device;
