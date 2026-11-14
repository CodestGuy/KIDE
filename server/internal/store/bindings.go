package store

import (
	"context"
	"database/sql"
	"errors"
	"fmt"
	"time"
)

var (
	ErrBindingConflict = errors.New("OJ account is already bound to another KIDE account")
	ErrBindingRequired = errors.New("OJ account is not bound to this KIDE account")
)

// OJAccountBinding is the unique ownership relation for one external OJ UID.
// The external UID is stored as a canonical decimal string and is never used as
// a KIDE username.
type OJAccountBinding struct {
	OJCode      string
	ExternalUID string
	UserID      string
	CreatedAt   time.Time
}

func (s *Store) FindOJAccountBinding(ctx context.Context, ojCode,
	externalUID string) (OJAccountBinding, error) {
	var binding OJAccountBinding
	err := s.db.QueryRowContext(ctx, `
		SELECT oj_code, external_uid, kide_user_id, created_at
		FROM oj_account_bindings
		WHERE oj_code = $1 AND external_uid = $2`,
		ojCode, externalUID,
	).Scan(&binding.OJCode, &binding.ExternalUID, &binding.UserID,
		&binding.CreatedAt)
	if errors.Is(err, sql.ErrNoRows) {
		return OJAccountBinding{}, ErrNotFound
	}
	if err != nil {
		return OJAccountBinding{}, err
	}
	return binding, nil
}

// FindOJAccountBindingForUser returns this KIDE user's binding for an OJ UID.
// A different KIDE user may hold another binding with the same OJ UID.
func (s *Store) FindOJAccountBindingForUser(ctx context.Context, userID,
	ojCode, externalUID string) (OJAccountBinding, error) {
	var binding OJAccountBinding
	err := s.db.QueryRowContext(ctx, `
		SELECT oj_code, external_uid, kide_user_id, created_at
		FROM oj_account_bindings
		WHERE kide_user_id = $1 AND oj_code = $2 AND external_uid = $3`,
		userID, ojCode, externalUID,
	).Scan(&binding.OJCode, &binding.ExternalUID, &binding.UserID,
		&binding.CreatedAt)
	if errors.Is(err, sql.ErrNoRows) {
		return OJAccountBinding{}, ErrNotFound
	}
	if err != nil {
		return OJAccountBinding{}, err
	}
	return binding, nil
}

// ClaimOJAccountBinding records that this KIDE account used this OJ UID.
// The same OJ UID may also be claimed by another KIDE account.
func (s *Store) ClaimOJAccountBinding(ctx context.Context, userID, ojCode,
	externalUID string) (OJAccountBinding, bool, error) {
	tx, err := s.db.BeginTx(ctx, nil)
	if err != nil {
		return OJAccountBinding{}, false, err
	}
	defer func() { _ = tx.Rollback() }()

	var binding OJAccountBinding
	err = tx.QueryRowContext(ctx, `
		INSERT INTO oj_account_bindings
			(id, oj_code, external_uid, kide_user_id)
		VALUES ($1, $2, $3, $4)
		ON CONFLICT (kide_user_id, oj_code, external_uid) DO NOTHING
		RETURNING oj_code, external_uid, kide_user_id, created_at`,
		newUUID(), ojCode, externalUID, userID,
	).Scan(&binding.OJCode, &binding.ExternalUID, &binding.UserID,
		&binding.CreatedAt)
	created := true
	if errors.Is(err, sql.ErrNoRows) {
		created = false
		err = tx.QueryRowContext(ctx, `
			SELECT oj_code, external_uid, kide_user_id, created_at
			FROM oj_account_bindings
			WHERE kide_user_id = $1 AND oj_code = $2 AND external_uid = $3`,
			userID, ojCode, externalUID,
		).Scan(&binding.OJCode, &binding.ExternalUID, &binding.UserID,
			&binding.CreatedAt)
	}
	if err != nil {
		return OJAccountBinding{}, false, fmt.Errorf("claim OJ binding: %w", err)
	}
	if err := tx.Commit(); err != nil {
		return OJAccountBinding{}, false, fmt.Errorf("commit OJ binding: %w", err)
	}
	return binding, created, nil
}

// ensureOJAccountBinding adds this KIDE user's association with the OJ UID
// inside a caller-owned transaction.  It intentionally never rejects a UID
// because another KIDE account also uses it.
func ensureOJAccountBinding(ctx context.Context, tx *sql.Tx, userID, ojCode,
	externalUID string) error {
	if externalUID == "" {
		return nil
	}
	if _, err := tx.ExecContext(ctx, `
		INSERT INTO oj_account_bindings
			(id, oj_code, external_uid, kide_user_id)
		VALUES ($1, $2, $3, $4)
		ON CONFLICT (kide_user_id, oj_code, external_uid) DO NOTHING`,
		newUUID(), ojCode, externalUID, userID); err != nil {
		return fmt.Errorf("record OJ account binding: %w", err)
	}
	return nil
}
