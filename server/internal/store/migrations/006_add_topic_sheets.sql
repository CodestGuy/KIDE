-- Versioned system topic sheets.  User progress is deliberately not stored
-- here: it is derived from the existing server-confirmed user_solved_problems.
CREATE TABLE IF NOT EXISTS topic_sheets (
    id text PRIMARY KEY,
    scope text NOT NULL DEFAULT 'system',
    owner_id uuid REFERENCES users(id) ON DELETE CASCADE,
    name text NOT NULL,
    root_node_id text,
    schema_version integer NOT NULL DEFAULT 1,
    tree_version bigint NOT NULL DEFAULT 1,
    content_hash text NOT NULL DEFAULT '',
    updated_at timestamptz NOT NULL DEFAULT now(),
    CONSTRAINT topic_sheets_scope_check CHECK (scope IN ('system', 'user'))
);

CREATE TABLE IF NOT EXISTS topic_nodes (
    sheet_id text NOT NULL REFERENCES topic_sheets(id) ON DELETE CASCADE,
    id text NOT NULL,
    parent_id text,
    name text NOT NULL,
    description text NOT NULL DEFAULT '',
    sort_order integer NOT NULL DEFAULT 0,
    metadata jsonb NOT NULL DEFAULT '{}'::jsonb,
    PRIMARY KEY (sheet_id, id),
    CONSTRAINT topic_nodes_parent_fk FOREIGN KEY (sheet_id, parent_id)
        REFERENCES topic_nodes(sheet_id, id) ON DELETE CASCADE
        DEFERRABLE INITIALLY DEFERRED
);

CREATE INDEX IF NOT EXISTS topic_nodes_sheet_parent_idx
    ON topic_nodes (sheet_id, parent_id, sort_order, id);

CREATE TABLE IF NOT EXISTS topic_problems (
    id bigserial PRIMARY KEY,
    sheet_id text NOT NULL,
    node_id text NOT NULL,
    oj_code text NOT NULL,
    problem_id varchar(64) NOT NULL,
    title text NOT NULL DEFAULT '',
    sort_order integer NOT NULL DEFAULT 0,
    metadata jsonb NOT NULL DEFAULT '{}'::jsonb,
    CONSTRAINT topic_problems_node_fk FOREIGN KEY (sheet_id, node_id)
        REFERENCES topic_nodes(sheet_id, id) ON DELETE CASCADE,
    CONSTRAINT topic_problems_unique UNIQUE (sheet_id, node_id, oj_code, problem_id)
);

CREATE INDEX IF NOT EXISTS topic_problems_node_order_idx
    ON topic_problems (sheet_id, node_id, sort_order, id);

INSERT INTO topic_sheets
    (id, scope, name, root_node_id, schema_version, tree_version,
     content_hash, updated_at)
VALUES
    ('csp-j', 'system', 'CSP-J', 'csp-j', 1, 1,
     'bootstrap-csp-j-v1', '2026-11-14T00:00:00Z')
ON CONFLICT (id) DO NOTHING;

INSERT INTO topic_nodes
    (sheet_id, id, parent_id, name, description, sort_order, metadata)
VALUES
    ('csp-j', 'csp-j', NULL, 'CSP-J', 'CSP-J 知识路径', 0, '{}'::jsonb),
    ('csp-j', 'csp-j-graph', 'csp-j', '图论', '', 0, '{}'::jsonb),
    ('csp-j', 'csp-j-dp', 'csp-j', '动态规划', '', 1, '{}'::jsonb),
    ('csp-j', 'csp-j-search', 'csp-j', '搜索', '', 2, '{}'::jsonb),
    ('csp-j', 'csp-j-data-structures', 'csp-j', '数据结构', '', 3, '{}'::jsonb),
    ('csp-j', 'csp-j-math', 'csp-j', '数学', '', 4, '{}'::jsonb),
    ('csp-j', 'csp-j-basic-ideas', 'csp-j', '基础算法思想', '', 5, '{}'::jsonb)
ON CONFLICT (sheet_id, id) DO NOTHING;

INSERT INTO topic_problems
    (sheet_id, node_id, oj_code, problem_id, title, sort_order)
VALUES
    ('csp-j', 'csp-j', 'luogu', 'P1001', '', 0),
    ('csp-j', 'csp-j-graph', 'luogu', 'P1002', '', 0),
    ('csp-j', 'csp-j-dp', 'luogu', 'P1003', '', 0),
    ('csp-j', 'csp-j-search', 'luogu', 'P1004', '', 0),
    ('csp-j', 'csp-j-data-structures', 'luogu', 'P1005', '', 0),
    ('csp-j', 'csp-j-math', 'luogu', 'P1006', '', 0),
    ('csp-j', 'csp-j-basic-ideas', 'luogu', 'P1007', '', 0)
ON CONFLICT (sheet_id, node_id, oj_code, problem_id) DO NOTHING;
