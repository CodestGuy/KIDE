-- One external OJ account may be claimed by at most one KIDE account.
-- Other KIDE accounts can still use the same Luogu session for browsing and
-- submitting; only K-star ownership is unique.
CREATE TABLE IF NOT EXISTS oj_account_bindings (
    id uuid PRIMARY KEY,
    oj_code text NOT NULL,
    external_uid varchar(32) NOT NULL,
    kide_user_id uuid NOT NULL REFERENCES users(id) ON DELETE CASCADE,
    created_at timestamptz NOT NULL DEFAULT now(),
    UNIQUE (oj_code, external_uid)
);

CREATE INDEX IF NOT EXISTS oj_account_bindings_user_idx
    ON oj_account_bindings (kide_user_id, oj_code);
