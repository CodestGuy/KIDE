package httpapi

import (
	"testing"
	"time"

	"kide/server/internal/store"
)

func TestNormalizeOJProblem(t *testing.T) {
	oj, problem, ok := normalizeOJProblem(" Luogu ", " p1001 ")
	if !ok || oj != "luogu" || problem != "P1001" {
		t.Fatalf("unexpected normalization: %q %q %v", oj, problem, ok)
	}
	if _, _, ok := normalizeOJProblem("codeforces", "1800A"); ok {
		t.Fatal("unsupported OJ must be rejected")
	}
	if _, _, ok := normalizeOJProblem("luogu", "AT_abc123_a"); !ok {
		t.Fatal("RemoteJudge problem IDs with underscores must be accepted")
	}
	if _, _, ok := normalizeOJProblem("luogu", "P1001<script>"); ok {
		t.Fatal("invalid characters must be rejected")
	}
	if _, _, ok := normalizeOJProblem("luogu", "P"); ok {
		t.Fatal("problem id without digits must be rejected")
	}
}

func TestNormalizeRecordID(t *testing.T) {
	if value, ok := normalizeRecordID(""); !ok || value != "" {
		t.Fatal("empty record id should be allowed as unknown")
	}
	if value, ok := normalizeRecordID("123456"); !ok || value != "123456" {
		t.Fatal("numeric record id should pass")
	}
	if _, ok := normalizeRecordID("R123"); ok {
		t.Fatal("non-numeric record id should fail")
	}
	if _, ok := normalizeRecordID("123456789012345678901"); ok {
		t.Fatal("oversized record id should fail")
	}
}

func TestSolvedCursorRoundTrip(t *testing.T) {
	original := store.SolvedCursor{
		AcceptedAt: time.Date(2026, 11, 10, 10, 0, 0, 123456000, time.UTC),
		OJCode:     "luogu",
		ProblemID:  "P1001",
	}
	encoded := encodeSolvedCursor(original)
	decoded, ok := decodeSolvedCursor(encoded)
	if !ok {
		t.Fatal("cursor should decode")
	}
	if decoded.OJCode != original.OJCode || decoded.ProblemID != original.ProblemID ||
		!decoded.AcceptedAt.Equal(original.AcceptedAt) {
		t.Fatalf("cursor round trip mismatch: %#v", decoded)
	}
	if _, ok := decodeSolvedCursor("not-a-cursor"); ok {
		t.Fatal("invalid cursor should be rejected")
	}
}
