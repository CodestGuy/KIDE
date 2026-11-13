package kstars

import "testing"

func TestCatalogIdentity(t *testing.T) {
	catalog, err := Get()
	if err != nil {
		t.Fatalf("catalog load: %v", err)
	}
	if catalog.Version == "" {
		t.Fatal("empty catalog version")
	}
	if len(catalog.Colors) != 9 || len(catalog.skins) != 103 {
		t.Fatalf("unexpected catalog shape: colors=%d skins=%d",
			len(catalog.Colors), len(catalog.skins))
	}
	ids := make(map[string]bool, len(catalog.skins))
	plains := 0
	specials := 0
	for _, skin := range catalog.skins {
		if ids[skin.ID] {
			t.Fatalf("duplicate skin id %s", skin.ID)
		}
		ids[skin.ID] = true
		if skin.Color == "" || !ValidColor(skin.Color) {
			t.Fatalf("invalid skin color %s", skin.ID)
		}
		switch skin.Kind {
		case "plain":
			plains++
			if skin.ID != "kstar:plain:"+skin.Color {
				t.Fatalf("unstable plain id %s", skin.ID)
			}
		case "special":
			specials++
			if skin.ID == "" || skin.Asset == "" || skin.Thumbnail == "" {
				t.Fatalf("incomplete special skin %#v", skin)
			}
		default:
			t.Fatalf("invalid kind %s", skin.Kind)
		}
	}
	if plains != 9 || specials != 94 {
		t.Fatalf("unexpected plain/special counts: %d/%d", plains, specials)
	}
}

func TestChooseBoundaries(t *testing.T) {
	plain, ok := Choose(1, 20, 0)
	if !ok || plain.Kind != "plain" || plain.Color != "red" {
		t.Fatalf("roll 20 must be plain red: %#v", plain)
	}
	special, ok := Choose(1, 19, 0)
	if !ok || special.Kind != "special" || special.Color != "red" {
		t.Fatalf("roll 19 must be special red: %#v", special)
	}
	if _, ok := Choose(9, 0, 0); ok {
		t.Fatal("invalid difficulty must fail")
	}
	if _, ok := Choose(1, 100, 0); ok {
		t.Fatal("invalid roll must fail")
	}
}

func TestChooseNeverLeaksColor(t *testing.T) {
	for difficulty := 0; difficulty <= 8; difficulty++ {
		color, _ := DifficultyColor(difficulty)
		for roll := 0; roll < 20; roll++ {
			skin, ok := Choose(difficulty, roll, roll*7)
			if !ok || skin.Color != color {
				t.Fatalf("difficulty %d produced %#v", difficulty, skin)
			}
		}
	}
}
