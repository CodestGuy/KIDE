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

// ClaimOJAccountBinding is the atomic final guard.  The caller's optimistic
// pre-check is not trusted; UNIQUE(oj_code, external_uid) and this transaction
// decide the owner.  Re-claiming an existing binding by the same KIDE account is
// idempotent and does not move the creation timestamp.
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
		ON CONFLICT (oj_code, external_uid) DO NOTHING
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
			WHERE oj_code = $1 AND external_uid = $2`,
			ojCode, externalUID,
		).Scan(&binding.OJCode, &binding.ExternalUID, &binding.UserID,
			&binding.CreatedAt)
	}
	if err != nil {
		return OJAccountBinding{}, false, fmt.Errorf("claim OJ binding: %w", err)
	}
	if binding.UserID != userID {
		return OJAccountBinding{}, false, ErrBindingConflict
	}
	if err := tx.Commit(); err != nil {
		return OJAccountBinding{}, false, fmt.Errorf("commit OJ binding: %w", err)
	}
	return binding, created, nil
}

// VerifyOJAccountBinding checks ownership inside a caller-owned transaction.
func verifyOJAccountBinding(ctx context.Context, tx *sql.Tx, userID, ojCode,
	externalUID string) error {
	var owner string
	err := tx.QueryRowContext(ctx, `
		SELECT kide_user_id
		FROM oj_account_bindings
		WHERE oj_code = $1 AND external_uid = $2`,
		ojCode, externalUID,
	).Scan(&owner)
	if errors.Is(err, sql.ErrNoRows) {
		return ErrBindingRequired
	}
	if err != nil {
		return fmt.Errorf("read OJ binding: %w", err)
	}
	if owner != userID {
		return ErrBindingConflict
	}
	return nil
}
