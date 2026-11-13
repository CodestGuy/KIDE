package store

import (
	"context"
	"database/sql"
	"errors"
	"fmt"
	"time"
)

// KStarAward is the authoritative first-KIDE-AC record.  It is deliberately
// separate from user_solved_problems, which may contain history imported from
// a public OJ profile.
type KStarAward struct {
	ID             string
	OJCode         string
	ProblemID      string
	RecordID       string
	Difficulty     int
	SkinID         string
	CatalogVersion string
	AcquiredAt     time.Time
}

type KStarCollectionItem struct {
	SkinID string
	Count  int
}

// ClaimKStarAward inserts the first award for one user/problem atomically.
// The caller has already selected the legal server-side skin.  The unique
// constraint is the concurrency authority: if another client won, the existing
// row is returned and the second client's skin/time are discarded.
func (s *Store) ClaimKStarAward(ctx context.Context, userID, ojCode, problemID,
	recordID string, difficulty int, skinID, catalogVersion,
	externalUID string) (KStarAward, bool, error) {
	tx, err := s.db.BeginTx(ctx, nil)
	if err != nil {
		return KStarAward{}, false, err
	}
	defer func() { _ = tx.Rollback() }()

	if externalUID != "" {
		// A first KIDE AC is also the natural moment to establish the OJ
		// ownership relation.  This keeps the existing one-OJ-account/one-KIDE
		// rule while allowing a new user to receive the reward without having
		// to run the historical sync first.  If another KIDE account already
		// owns this OJ UID, the insert conflicts and the claim fails.
		if _, err := tx.ExecContext(ctx, `
			INSERT INTO oj_account_bindings
				(id, oj_code, external_uid, kide_user_id)
			VALUES ($1, $2, $3, $4)
			ON CONFLICT (oj_code, external_uid) DO NOTHING`,
			newUUID(), ojCode, externalUID, userID); err != nil {
			return KStarAward{}, false, fmt.Errorf("bind OJ account: %w", err)
		}
		var owner string
		if err := tx.QueryRowContext(ctx, `
			SELECT kide_user_id
			FROM oj_account_bindings
			WHERE oj_code = $1 AND external_uid = $2`,
			ojCode, externalUID).Scan(&owner); err != nil {
			return KStarAward{}, false, fmt.Errorf("read OJ binding: %w", err)
		}
		if owner != userID {
			return KStarAward{}, false, ErrBindingConflict
		}
	}

	var recordArg any
	if recordID != "" {
		recordArg = recordID
	}
	var award KStarAward
	err = tx.QueryRowContext(ctx, `
		INSERT INTO kide_ac_awards
			(id, user_id, oj_platform, problem_id, ac_record_id, difficulty,
			 skin_id, skin_catalog_version)
		VALUES ($1, $2, $3, $4, $5, $6, $7, $8)
		ON CONFLICT (user_id, oj_platform, problem_id) DO NOTHING
		RETURNING id, oj_platform, problem_id, COALESCE(ac_record_id, ''),
		          difficulty, skin_id, skin_catalog_version, acquired_at`,
		newUUID(), userID, ojCode, problemID, recordArg, difficulty, skinID, catalogVersion,
	).Scan(&award.ID, &award.OJCode, &award.ProblemID, &award.RecordID,
		&award.Difficulty, &award.SkinID, &award.CatalogVersion, &award.AcquiredAt)

	created := true
	if errors.Is(err, sql.ErrNoRows) {
		created = false
		err = tx.QueryRowContext(ctx, `
			SELECT id, oj_platform, problem_id, COALESCE(ac_record_id, ''),
			       difficulty, skin_id, skin_catalog_version, acquired_at
			FROM kide_ac_awards
			WHERE user_id = $1 AND oj_platform = $2 AND problem_id = $3`,
			userID, ojCode, problemID,
		).Scan(&award.ID, &award.OJCode, &award.ProblemID, &award.RecordID,
			&award.Difficulty, &award.SkinID, &award.CatalogVersion,
			&award.AcquiredAt)
	}
	if err != nil {
		return KStarAward{}, false, fmt.Errorf("claim k-star award: %w", err)
	}
	if err := tx.Commit(); err != nil {
		return KStarAward{}, false, fmt.Errorf("commit k-star award: %w", err)
	}
	return award, created, nil
}

func (s *Store) ListKStarCollection(ctx context.Context, userID string) ([]KStarCollectionItem, error) {
	rows, err := s.db.QueryContext(ctx, `
		SELECT skin_id, COUNT(*)
		FROM kide_ac_awards
		WHERE user_id = $1
		GROUP BY skin_id
		ORDER BY skin_id`, userID)
	if err != nil {
		return nil, err
	}
	defer rows.Close()
	items := make([]KStarCollectionItem, 0, 32)
	for rows.Next() {
		var item KStarCollectionItem
		if err := rows.Scan(&item.SkinID, &item.Count); err != nil {
			return nil, err
		}
		items = append(items, item)
	}
	return items, rows.Err()
}

func (s *Store) ListKStarAwards(ctx context.Context, userID string, limit int) ([]KStarAward, error) {
	rows, err := s.db.QueryContext(ctx, `
		SELECT id, oj_platform, problem_id, COALESCE(ac_record_id, ''),
		       difficulty, skin_id, skin_catalog_version, acquired_at
		FROM kide_ac_awards
		WHERE user_id = $1
		ORDER BY acquired_at DESC, id
		LIMIT $2`, userID, limit)
	if err != nil {
		return nil, err
	}
	defer rows.Close()
	items := make([]KStarAward, 0, limit)
	for rows.Next() {
		var item KStarAward
		if err := rows.Scan(&item.ID, &item.OJCode, &item.ProblemID, &item.RecordID,
			&item.Difficulty, &item.SkinID, &item.CatalogVersion,
			&item.AcquiredAt); err != nil {
			return nil, err
		}
		items = append(items, item)
	}
	return items, rows.Err()
}
