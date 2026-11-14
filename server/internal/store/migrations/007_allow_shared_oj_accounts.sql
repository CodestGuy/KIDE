-- A KIDE account may use the same external OJ account as another KIDE
-- account.  Progress and K-star ownership are scoped by the KIDE user, not by
-- the OJ UID.  Keep one binding row per (KIDE user, OJ, external UID), but
-- remove the global OJ-UID uniqueness.
ALTER TABLE oj_account_bindings
    DROP CONSTRAINT IF EXISTS oj_account_bindings_oj_code_external_uid_key;

ALTER TABLE oj_account_bindings
    ADD CONSTRAINT oj_account_bindings_user_oj_uid_key
    UNIQUE (kide_user_id, oj_code, external_uid);
