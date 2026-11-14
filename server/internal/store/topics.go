package store

import (
	"context"
	"database/sql"
	"encoding/json"
	"fmt"
	"sort"

	"kide/server/internal/topics"
)

// GetTopicSheet loads a sheet and its full validated nested tree.  The tree
// is small (one system sheet per curriculum) and is shared by manifest/tree
// reads.
func (s *Store) GetTopicSheet(ctx context.Context, sheetID string) (topics.Sheet, error) {
	var sheet topics.Sheet
	err := s.db.QueryRowContext(ctx, `
		SELECT id, name, scope, schema_version, tree_version,
		       content_hash, updated_at
		FROM topic_sheets
		WHERE id = $1 AND scope = 'system'`, sheetID,
	).Scan(&sheet.ID, &sheet.Name, &sheet.Scope, &sheet.SchemaVersion,
		&sheet.TreeVersion, &sheet.ContentHash, &sheet.UpdatedAt)
	if err == sql.ErrNoRows {
		return topics.Sheet{}, ErrNotFound
	}
	if err != nil {
		return topics.Sheet{}, err
	}
	sheet.UpdatedAt = sheet.UpdatedAt.UTC()

	rows, err := s.db.QueryContext(ctx, `
		SELECT id, COALESCE(parent_id, ''), name, description, sort_order, metadata
		FROM topic_nodes
		WHERE sheet_id = $1
		ORDER BY sort_order, id`, sheetID)
	if err != nil {
		return topics.Sheet{}, err
	}
	defer rows.Close()

	nodes := make(map[string]*topics.Node)
	for rows.Next() {
		node := &topics.Node{Problems: []topics.Problem{}, Children: []*topics.Node{}}
		var metadata []byte
		if err := rows.Scan(&node.ID, &node.ParentID, &node.Name, &node.Description,
			&node.SortOrder, &metadata); err != nil {
			return topics.Sheet{}, err
		}
		if len(metadata) > 0 {
			if err := json.Unmarshal(metadata, &node.Metadata); err != nil {
				return topics.Sheet{}, fmt.Errorf("decode node metadata: %w", err)
			}
		}
		nodes[node.ID] = node
	}
	if err := rows.Err(); err != nil {
		return topics.Sheet{}, err
	}

	problemRows, err := s.db.QueryContext(ctx, `
		SELECT node_id, oj_code, problem_id, title, sort_order
		FROM topic_problems
		WHERE sheet_id = $1
		ORDER BY sort_order, id`, sheetID)
	if err != nil {
		return topics.Sheet{}, err
	}
	defer problemRows.Close()
	for problemRows.Next() {
		var nodeID string
		var problem topics.Problem
		if err := problemRows.Scan(&nodeID, &problem.OJ, &problem.ProblemID,
			&problem.Title, &problem.SortOrder); err != nil {
			return topics.Sheet{}, err
		}
		if node := nodes[nodeID]; node != nil {
			node.Problems = append(node.Problems, problem)
		}
	}
	if err := problemRows.Err(); err != nil {
		return topics.Sheet{}, err
	}

	for _, node := range nodes {
		if node.ParentID == "" {
			continue
		}
		if parent := nodes[node.ParentID]; parent != nil {
			parent.Children = append(parent.Children, node)
		}
	}
	for _, node := range nodes {
		sort.SliceStable(node.Problems, func(i, j int) bool {
			if node.Problems[i].SortOrder != node.Problems[j].SortOrder {
				return node.Problems[i].SortOrder < node.Problems[j].SortOrder
			}
			return node.Problems[i].ProblemID < node.Problems[j].ProblemID
		})
		sort.SliceStable(node.Children, func(i, j int) bool {
			if node.Children[i].SortOrder != node.Children[j].SortOrder {
				return node.Children[i].SortOrder < node.Children[j].SortOrder
			}
			return node.Children[i].Name < node.Children[j].Name
		})
	}
	sheet.Tree = topics.Tree{ID: sheet.ID, Name: sheet.Name}
	if root := nodes[sheet.ID]; root != nil {
		sheet.Tree.Root = root
	} else {
		// Fall back to a root node whose parent is empty, supporting sheets
		// whose root id differs from the sheet id.
		for _, node := range nodes {
			if node.ParentID == "" {
				sheet.Tree.Root = node
				break
			}
		}
	}
	if sheet.Tree.Root == nil {
		return topics.Sheet{}, ErrNotFound
	}
	return sheet, nil
}

// ReplaceSystemTopicTree atomically replaces a system sheet's nodes/problems.
// User progress lives in user_solved_problems and is never deleted here.
func (s *Store) ReplaceSystemTopicTree(ctx context.Context, sheetID string,
	tree topics.Tree, name string) (topics.Sheet, error) {
	if tree.ID != sheetID {
		return topics.Sheet{}, fmt.Errorf("tree id must match sheet id")
	}
	if name == "" {
		name = tree.Name
	}
	if err := topics.Validate(tree); err != nil {
		return topics.Sheet{}, err
	}
	hash := topics.Hash(tree)
	tx, err := s.db.BeginTx(ctx, nil)
	if err != nil {
		return topics.Sheet{}, err
	}
	defer tx.Rollback()

	var existingVersion int64
	if err := tx.QueryRowContext(ctx, `
		SELECT tree_version FROM topic_sheets
		WHERE id = $1 AND scope = 'system' FOR UPDATE`, sheetID,
	).Scan(&existingVersion); err != nil {
		if err == sql.ErrNoRows {
			return topics.Sheet{}, ErrNotFound
		}
		return topics.Sheet{}, err
	}

	if _, err := tx.ExecContext(ctx,
		`DELETE FROM topic_nodes WHERE sheet_id = $1`, sheetID); err != nil {
		return topics.Sheet{}, err
	}
	var insertNode func(parentID string, node *topics.Node) error
	insertNode = func(parentID string, node *topics.Node) error {
		metadata, _ := json.Marshal(node.Metadata)
		if _, err := tx.ExecContext(ctx, `
			INSERT INTO topic_nodes
				(sheet_id, id, parent_id, name, description, sort_order, metadata)
			VALUES ($1, $2, NULLIF($3, ''), $4, $5, $6, $7::jsonb)`,
			sheetID, node.ID, parentID, node.Name, node.Description,
			node.SortOrder, string(metadata)); err != nil {
			return err
		}
		for _, problem := range node.Problems {
			problemMetadata := []byte(`{}`)
			if _, err := tx.ExecContext(ctx, `
				INSERT INTO topic_problems
					(sheet_id, node_id, oj_code, problem_id, title, sort_order, metadata)
				VALUES ($1, $2, $3, $4, $5, $6, $7::jsonb)`,
				sheetID, node.ID, problem.OJ, problem.ProblemID, problem.Title,
				problem.SortOrder, string(problemMetadata)); err != nil {
				return err
			}
		}
		for _, child := range node.Children {
			if err := insertNode(node.ID, child); err != nil {
				return err
			}
		}
		return nil
	}
	if err := insertNode("", tree.Root); err != nil {
		return topics.Sheet{}, err
	}

	var updated topics.Sheet
	if err := tx.QueryRowContext(ctx, `
		UPDATE topic_sheets
		SET name = $2, root_node_id = $3, schema_version = 1,
		    tree_version = tree_version + 1, content_hash = $4, updated_at = now()
		WHERE id = $1
		RETURNING id, name, scope, schema_version, tree_version,
		          content_hash, updated_at`,
		sheetID, name, tree.Root.ID, hash,
	).Scan(&updated.ID, &updated.Name, &updated.Scope, &updated.SchemaVersion,
		&updated.TreeVersion, &updated.ContentHash, &updated.UpdatedAt); err != nil {
		return topics.Sheet{}, err
	}
	updated.UpdatedAt = updated.UpdatedAt.UTC()
	updated.Tree = tree
	if err := tx.Commit(); err != nil {
		return topics.Sheet{}, err
	}
	return updated, nil
}

func (s *Store) SolvedProblemKeys(ctx context.Context, userID string) ([]string, error) {
	rows, err := s.db.QueryContext(ctx, `
		SELECT oj_code, problem_id
		FROM user_solved_problems
		WHERE user_id = $1
		ORDER BY oj_code, problem_id`, userID)
	if err != nil {
		return nil, err
	}
	defer rows.Close()
	var result []string
	for rows.Next() {
		var oj, problemID string
		if err := rows.Scan(&oj, &problemID); err != nil {
			return nil, err
		}
		result = append(result, oj+":"+problemID)
	}
	return result, rows.Err()
}
