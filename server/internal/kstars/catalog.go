package kstars

import (
	_ "embed"
	"encoding/json"
	"fmt"
	"sync"
)

// The JSON is the same canonical file used by the client catalog builder.
//
//go:embed catalog.json
var catalogBytes []byte

type Skin struct {
	ID        string `json:"id"`
	Color     string `json:"color"`
	Kind      string `json:"kind"`
	Asset     string `json:"asset"`
	Thumbnail string `json:"thumbnail"`
	SHA256    string `json:"sha256"`
}

type catalogFile struct {
	Version string   `json:"version"`
	Colors  []string `json:"colors"`
	Count   int      `json:"count"`
	Skins   []Skin   `json:"skins"`
}

type Catalog struct {
	Version string
	Colors  []string
	skins   []Skin
	byID    map[string]Skin
	plain   map[string]Skin
	special map[string][]Skin
}

var (
	once      sync.Once
	shared    *Catalog
	sharedErr error
)

func load() {
	var file catalogFile
	if err := json.Unmarshal(catalogBytes, &file); err != nil {
		sharedErr = fmt.Errorf("parse k-star catalog: %w", err)
		return
	}
	if file.Version == "" || len(file.Colors) != 9 || file.Count != len(file.Skins) {
		sharedErr = fmt.Errorf("invalid k-star catalog metadata")
		return
	}
	c := &Catalog{
		Version: file.Version,
		Colors:  append([]string(nil), file.Colors...),
		skins:   append([]Skin(nil), file.Skins...),
		byID:    make(map[string]Skin, len(file.Skins)),
		plain:   make(map[string]Skin, 9),
		special: make(map[string][]Skin, 9),
	}
	for _, skin := range file.Skins {
		if skin.ID == "" || skin.Color == "" || skin.Kind == "" {
			sharedErr = fmt.Errorf("invalid empty k-star skin")
			return
		}
		if _, exists := c.byID[skin.ID]; exists {
			sharedErr = fmt.Errorf("duplicate k-star skin id %q", skin.ID)
			return
		}
		c.byID[skin.ID] = skin
		switch skin.Kind {
		case "plain":
			if _, exists := c.plain[skin.Color]; exists {
				sharedErr = fmt.Errorf("duplicate plain skin for %s", skin.Color)
				return
			}
			c.plain[skin.Color] = skin
		case "special":
			c.special[skin.Color] = append(c.special[skin.Color], skin)
		default:
			sharedErr = fmt.Errorf("invalid skin kind %q", skin.Kind)
			return
		}
	}
	for _, color := range c.Colors {
		if _, ok := c.plain[color]; !ok {
			sharedErr = fmt.Errorf("missing plain skin for %s", color)
			return
		}
	}
	shared = c
}

func Get() (*Catalog, error) {
	once.Do(load)
	return shared, sharedErr
}

func Version() string {
	c, err := Get()
	if err != nil {
		return ""
	}
	return c.Version
}

func All() []Skin {
	c, err := Get()
	if err != nil {
		return nil
	}
	return append([]Skin(nil), c.skins...)
}

func SkinByID(id string) (Skin, bool) {
	c, err := Get()
	if err != nil {
		return Skin{}, false
	}
	skin, ok := c.byID[id]
	return skin, ok
}

func PlainID(color string) (string, bool) {
	c, err := Get()
	if err != nil {
		return "", false
	}
	skin, ok := c.plain[color]
	return skin.ID, ok
}

func SpecialForColor(color string) []Skin {
	c, err := Get()
	if err != nil {
		return nil
	}
	return append([]Skin(nil), c.special[color]...)
}

func ValidColor(color string) bool {
	c, err := Get()
	if err != nil {
		return false
	}
	for _, candidate := range c.Colors {
		if candidate == color {
			return true
		}
	}
	return false
}

// DifficultyColor mirrors the client's official Luogu difficulty palette.
// The server owns this mapping for reward allocation.
func DifficultyColor(difficulty int) (string, bool) {
	switch difficulty {
	case 0:
		return "gray", true
	case 1:
		return "red", true
	case 2:
		return "orange", true
	case 3:
		return "yellow", true
	case 4:
		return "green", true
	case 5:
		return "cyan", true
	case 6:
		return "blue", true
	case 7:
		return "purple", true
	case 8:
		return "black", true
	default:
		return "", false
	}
}

// Choose returns the server-authoritative skin for a 0..99 roll and a pick
// index.  rolls 0..19 enter the special branch; if a color has no special
// assets the plain skin is returned without a second roll.
func Choose(difficulty, roll, pick int) (Skin, bool) {
	color, ok := DifficultyColor(difficulty)
	if !ok || roll < 0 || roll > 99 || pick < 0 {
		return Skin{}, false
	}
	c, err := Get()
	if err != nil {
		return Skin{}, false
	}
	if roll < 20 {
		specials := c.special[color]
		if len(specials) > 0 {
			return specials[pick%len(specials)], true
		}
	}
	skin, exists := c.plain[color]
	return skin, exists
}
