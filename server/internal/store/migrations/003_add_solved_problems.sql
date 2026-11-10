-- Shared per-problem metadata and per-user solved relations.
-- Difficulty scales are OJ-specific; no global numeric constraint is applied.
CREATE TABLE IF NOT EXISTS oj_problem_metadata (
    oj_code text NOT NULL,
    problem_id varchar(64) NOT NULL,
    difficulty_value integer,
    difficulty_source text NOT NULL DEFAULT 'client_observed',
    difficulty_updated_at timestamptz NOT NULL DEFAULT now(),
    PRIMARY KEY (oj_code, problem_id)
);

CREATE TABLE IF NOT EXISTS user_solved_problems (
    user_id uuid NOT NULL REFERENCES users(id) ON DELETE CASCADE,
    oj_code text NOT NULL,
    problem_id varchar(64) NOT NULL,
    first_accepted_at timestamptz NOT NULL DEFAULT now(),
    record_id varchar(64),
    created_at timestamptz NOT NULL DEFAULT now(),
    PRIMARY KEY (user_id, oj_code, problem_id),
    FOREIGN KEY (oj_code, problem_id)
        REFERENCES oj_problem_metadata (oj_code, problem_id)
);

-- Keyset pagination order for one user's solved list.
CREATE INDEX IF NOT EXISTS user_solved_problems_user_time_idx
    ON user_solved_problems (user_id, first_accepted_at, oj_code, problem_id);
