package httpapi

import "testing"

func TestNormalizeExternalUID(t *testing.T) {
	if value, ok := normalizeExternalUID(" 1591127 "); !ok || value != "1591127" {
		t.Fatalf("unexpected uid normalization: %q %v", value, ok)
	}
	for _, bad := range []string{"", "0", "0123", "12a3", "-1", "123456789012345678901"} {
		if _, ok := normalizeExternalUID(bad); ok {
			t.Fatalf("invalid uid %q should be rejected", bad)
		}
	}
}

func TestNormalizeOJCode(t *testing.T) {
	if value, ok := normalizeOJCode(" Luogu "); !ok || value != "luogu" {
		t.Fatalf("unexpected oj normalization: %q %v", value, ok)
	}
	if _, ok := normalizeOJCode("codeforces"); ok {
		t.Fatal("unsupported OJ must be rejected")
	}
}
