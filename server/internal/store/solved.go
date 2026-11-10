package store

import (
	"context"
	"database/sql"
	"errors"
	"fmt"
	"time"
)

// SolvedProblem is a user-visible solved relation.  Difficulty is shared
// metadata, not a per-user copy.
type SolvedProblem struct {
	OJCode     string
	ProblemID  string
	Difficulty *int
	AcceptedAt time.Time
}

// SolvedCursor is the stable keyset position for solved-problem pagination.
type SolvedCursor struct {
	AcceptedAt time.Time
	OJCode     string
	ProblemID  string
}

// RecordSolvedProblem inserts shared metadata and the user relation atomically.
// The caller supplies the difficulty candidate; the first non-NULL value wins
// so a later client cannot silently poison an already-known shared value.
func (s *Store) RecordSolvedProblem(ctx context.Context, userID, ojCode, problemID,
	recordID string, difficulty *int) (SolvedProblem, bool, error) {
	return s.recordSolvedProblem(ctx, userID, ojCode, problemID, recordID,
		difficulty, "")
}

// RecordBoundSolvedProblem records an automatic AC only after checking the
// unique OJ binding in the same transaction.  An empty externalUID is the
// legacy path used by older clients that cannot provide it.
func (s *Store) RecordBoundSolvedProblem(ctx context.Context, userID, ojCode,
	problemID, recordID string, difficulty *int,
	externalUID string) (SolvedProblem, bool, error) {
	return s.recordSolvedProblem(ctx, userID, ojCode, problemID, recordID,
		difficulty, externalUID)
}

func (s *Store) recordSolvedProblem(ctx context.Context, userID, ojCode, problemID,
	recordID string, difficulty *int, externalUID string) (SolvedProblem, bool, error) {
	tx, err := s.db.BeginTx(ctx, nil)
	if err != nil {
		return SolvedProblem{}, false, err
	}
	defer func() { _ = tx.Rollback() }()

	if externalUID != "" {
		if err := verifyOJAccountBinding(ctx, tx, userID, ojCode, externalUID); err != nil {
			return SolvedProblem{}, false, err
		}
	}

	var difficultyArg any
	if difficulty != nil {
		difficultyArg = *difficulty
	}
	if _, err := tx.ExecContext(ctx, `
		INSERT INTO oj_problem_metadata
			(oj_code, problem_id, difficulty_value, difficulty_source)
		VALUES ($1, $2, $3, 'client_observed')
		ON CONFLICT (oj_code, problem_id) DO UPDATE
		SET difficulty_value = COALESCE(
				oj_problem_metadata.difficulty_value,
				EXCLUDED.difficulty_value
			),
			difficulty_updated_at = CASE
				WHEN oj_problem_metadata.difficulty_value IS NULL
					AND EXCLUDED.difficulty_value IS NOT NULL
				THEN now()
				ELSE oj_problem_metadata.difficulty_updated_at
			END`,
		ojCode, problemID, difficultyArg); err != nil {
		return SolvedProblem{}, false, fmt.Errorf("upsert problem metadata: %w", err)
	}

	var recordArg any
	if recordID != "" {
		recordArg = recordID
	}
	var acceptedAt time.Time
	err = tx.QueryRowContext(ctx, `
		INSERT INTO user_solved_problems
			(user_id, oj_code, problem_id, record_id)
		VALUES ($1, $2, $3, $4)
		ON CONFLICT (user_id, oj_code, problem_id) DO NOTHING
		RETURNING first_accepted_at`,
		userID, ojCode, problemID, recordArg).Scan(&acceptedAt)
	created := true
	if errors.Is(err, sql.ErrNoRows) {
		created = false
		err = tx.QueryRowContext(ctx, `
			SELECT first_accepted_at
			FROM user_solved_problems
			WHERE user_id = $1 AND oj_code = $2 AND problem_id = $3`,
			userID, ojCode, problemID).Scan(&acceptedAt)
	}
	if err != nil {
		return SolvedProblem{}, false, fmt.Errorf("record solved problem: %w", err)
	}

	var storedDifficulty sql.NullInt64
	if err := tx.QueryRowContext(ctx, `
		SELECT difficulty_value
		FROM oj_problem_metadata
		WHERE oj_code = $1 AND problem_id = $2`,
		ojCode, problemID).Scan(&storedDifficulty); err != nil {
		return SolvedProblem{}, false, fmt.Errorf("read problem metadata: %w", err)
	}
	problem := SolvedProblem{
		OJCode:     ojCode,
		ProblemID:  problemID,
		AcceptedAt: acceptedAt,
	}
	if storedDifficulty.Valid {
		value := int(storedDifficulty.Int64)
		problem.Difficulty = &value
	}
	if err := tx.Commit(); err != nil {
		return SolvedProblem{}, false, fmt.Errorf("commit solved problem: %w", err)
	}
	return problem, created, nil
}

// OJSolvedBatchItem is one historical AC entry from a public practice page.
type OJSolvedBatchItem struct {
	ProblemID  string
	Difficulty *int
}

// OJSolvedBatchResult reports server-confirmed idempotent progress.
type OJSolvedBatchResult struct {
	Added    int
	Existing int
	Received int
}

// UpsertOJSolvedBatch writes one atomic batch after verifying that the OJ UID
// belongs to this KIDE user.  Existing first_accepted_at values and non-NULL
// shared difficulties are preserved.  No page-derived deletion is performed:
// the new cloud set is the union of the old and imported sets.
func (s *Store) UpsertOJSolvedBatch(ctx context.Context, userID, ojCode,
	externalUID string, items []OJSolvedBatchItem) (OJSolvedBatchResult, error) {
	tx, err := s.db.BeginTx(ctx, nil)
	if err != nil {
		return OJSolvedBatchResult{}, err
	}
	defer func() { _ = tx.Rollback() }()

	if err := verifyOJAccountBinding(ctx, tx, userID, ojCode, externalUID); err != nil {
		return OJSolvedBatchResult{}, err
	}

	result := OJSolvedBatchResult{Received: len(items)}
	for _, item := range items {
		var difficultyArg any
		if item.Difficulty != nil {
			difficultyArg = *item.Difficulty
		}
		if _, err := tx.ExecContext(ctx, `
			INSERT INTO oj_problem_metadata
				(oj_code, problem_id, difficulty_value, difficulty_source)
			VALUES ($1, $2, $3, 'luogu_practice')
			ON CONFLICT (oj_code, problem_id) DO UPDATE
			SET difficulty_value = COALESCE(
					oj_problem_metadata.difficulty_value,
					EXCLUDED.difficulty_value
				),
				difficulty_source = CASE
					WHEN oj_problem_metadata.difficulty_value IS NULL
						AND EXCLUDED.difficulty_value IS NOT NULL
					THEN 'luogu_practice'
					ELSE oj_problem_metadata.difficulty_source
				END,
				difficulty_updated_at = CASE
					WHEN oj_problem_metadata.difficulty_value IS NULL
						AND EXCLUDED.difficulty_value IS NOT NULL
					THEN now()
					ELSE oj_problem_metadata.difficulty_updated_at
				END`,
			ojCode, item.ProblemID, difficultyArg); err != nil {
			return OJSolvedBatchResult{}, fmt.Errorf("upsert batch metadata: %w", err)
		}
		tag, err := tx.ExecContext(ctx, `
			INSERT INTO user_solved_problems
				(user_id, oj_code, problem_id)
			VALUES ($1, $2, $3)
			ON CONFLICT (user_id, oj_code, problem_id) DO NOTHING`,
			userID, ojCode, item.ProblemID)
		if err != nil {
			return OJSolvedBatchResult{}, fmt.Errorf("insert batch solved item: %w", err)
		}
		if affected, err := tag.RowsAffected(); err == nil && affected > 0 {
			result.Added++
		} else {
			result.Existing++
		}
	}
	if err := tx.Commit(); err != nil {
		return OJSolvedBatchResult{}, fmt.Errorf("commit solved batch: %w", err)
	}
	return result, nil
}

// ListSolvedProblems returns one user's relations in stable keyset order.
// The extra row is used by the HTTP layer to decide whether next_cursor exists.
func (s *Store) ListSolvedProblems(ctx context.Context, userID string, limit int,
	after *SolvedCursor) ([]SolvedProblem, bool, error) {
	query := `
		SELECT usp.oj_code, usp.problem_id, opm.difficulty_value,
		       usp.first_accepted_at
		FROM user_solved_problems usp
		JOIN oj_problem_metadata opm
		  ON opm.oj_code = usp.oj_code AND opm.problem_id = usp.problem_id
		WHERE usp.user_id = $1`
	args := []any{userID}
	if after != nil {
		query += `
		  AND (usp.first_accepted_at > $2
		       OR (usp.first_accepted_at = $2 AND usp.oj_code > $3)
		       OR (usp.first_accepted_at = $2 AND usp.oj_code = $3
		           AND usp.problem_id > $4))`
		args = append(args, after.AcceptedAt.UTC(), after.OJCode, after.ProblemID)
	}
	query += `
		ORDER BY usp.first_accepted_at, usp.oj_code, usp.problem_id
		LIMIT $` + fmt.Sprint(len(args)+1)
	args = append(args, limit+1)

	rows, err := s.db.QueryContext(ctx, query, args...)
	if err != nil {
		return nil, false, err
	}
	defer rows.Close()

	items := make([]SolvedProblem, 0, limit+1)
	for rows.Next() {
		var item SolvedProblem
		var difficulty sql.NullInt64
		if err := rows.Scan(&item.OJCode, &item.ProblemID, &difficulty,
			&item.AcceptedAt); err != nil {
			return nil, false, err
		}
		if difficulty.Valid {
			value := int(difficulty.Int64)
			item.Difficulty = &value
		}
		items = append(items, item)
	}
	if err := rows.Err(); err != nil {
		return nil, false, err
	}
	hasMore := len(items) > limit
	if hasMore {
		items = items[:limit]
	}
	return items, hasMore, nil
}
