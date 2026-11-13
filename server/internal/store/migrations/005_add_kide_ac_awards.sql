CREATE TABLE IF NOT EXISTS kide_ac_awards (
    id uuid PRIMARY KEY,
    user_id uuid NOT NULL REFERENCES users(id) ON DELETE CASCADE,
    oj_platform text NOT NULL,
    problem_id varchar(64) NOT NULL,
    ac_record_id varchar(64),
    difficulty smallint NOT NULL,
    skin_id text NOT NULL,
    skin_catalog_version text NOT NULL,
    acquired_at timestamptz NOT NULL DEFAULT now(),
    UNIQUE (user_id, oj_platform, problem_id)
);

CREATE INDEX IF NOT EXISTS kide_ac_awards_user_acquired_idx
    ON kide_ac_awards (user_id, acquired_at);

CREATE INDEX IF NOT EXISTS kide_ac_awards_user_skin_idx
    ON kide_ac_awards (user_id, skin_id);
