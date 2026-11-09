package auth

import (
	"crypto/rand"
	"crypto/sha256"
	"encoding/base64"
)

const tokenBytes = 32

// NewToken creates an opaque bearer token.  Only its SHA-256 digest is stored
// in PostgreSQL; the raw token is returned to the client once.
func NewToken() (string, []byte, error) {
	raw := make([]byte, tokenBytes)
	if _, err := rand.Read(raw); err != nil {
		return "", nil, err
	}
	token := base64.RawURLEncoding.EncodeToString(raw)
	sum := sha256.Sum256([]byte(token))
	return token, sum[:], nil
}

// HashToken validates the shape of a presented token and hashes the exact
// wire representation, matching NewToken.
func HashToken(token string) ([]byte, error) {
	raw, err := base64.RawURLEncoding.DecodeString(token)
	if err != nil || len(raw) != tokenBytes {
		return nil, ErrInvalidToken
	}
	sum := sha256.Sum256([]byte(token))
	return sum[:], nil
}
