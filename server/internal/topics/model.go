package topics

import (
	"crypto/sha256"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"sort"
	"strings"
	"time"
)

// Sheet is the server-side topic sheet envelope.  The tree is nested for
// transport, while the database stores the same nodes relationally.
type Sheet struct {
	ID            string    `json:"id"`
	Name          string    `json:"name"`
	Scope         string    `json:"scope"`
	SchemaVersion int       `json:"schemaVersion"`
	TreeVersion   int64     `json:"treeVersion"`
	ContentHash   string    `json:"contentHash"`
	UpdatedAt     time.Time `json:"updatedAt"`
	Tree          Tree      `json:"tree"`
}

type Tree struct {
	ID   string `json:"id"`
	Name string `json:"name"`
	Root *Node  `json:"root"`
}

type Node struct {
	ID          string    `json:"id"`
	ParentID    string    `json:"parentId,omitempty"`
	Name        string    `json:"name"`
	Description string    `json:"description,omitempty"`
	SortOrder   int       `json:"sortOrder"`
	Metadata    any       `json:"metadata,omitempty"`
	Problems    []Problem `json:"problems"`
	Children    []*Node   `json:"children"`
}

type Problem struct {
	ID        int64  `json:"id,omitempty"`
	OJ        string `json:"oj"`
	ProblemID string `json:"problemId"`
	Title     string `json:"title,omitempty"`
	SortOrder int    `json:"sortOrder"`
}

// ParseTree accepts either the tree envelope or a bare sheet object.
func ParseTree(raw []byte) (Tree, error) {
	var envelope struct {
		Tree *Tree `json:"tree"`
	}
	if err := json.Unmarshal(raw, &envelope); err != nil {
		return Tree{}, fmt.Errorf("decode topic sheet: %w", err)
	}
	if envelope.Tree == nil || envelope.Tree.Root == nil {
		return Tree{}, errors.New("topic tree is missing")
	}
	if err := Validate(*envelope.Tree); err != nil {
		return Tree{}, err
	}
	return *envelope.Tree, nil
}

func Validate(tree Tree) error {
	if strings.TrimSpace(tree.ID) == "" {
		return errors.New("tree id is required")
	}
	if tree.Root == nil {
		return errors.New("tree root is required")
	}
	seen := map[string]bool{}
	var walk func(*Node, int) error
	walk = func(node *Node, depth int) error {
		if node == nil {
			return errors.New("nil node")
		}
		if depth > 64 {
			return errors.New("topic tree is too deep")
		}
		node.ID = strings.TrimSpace(node.ID)
		if node.ID == "" {
			return errors.New("node id is required")
		}
		if seen[node.ID] {
			return fmt.Errorf("duplicate node id %q", node.ID)
		}
		seen[node.ID] = true
		if strings.TrimSpace(node.Name) == "" {
			return fmt.Errorf("node %q name is required", node.ID)
		}
		problemSeen := map[string]bool{}
		for i := range node.Problems {
			p := &node.Problems[i]
			p.OJ = strings.ToLower(strings.TrimSpace(p.OJ))
			p.ProblemID = strings.TrimSpace(p.ProblemID)
			if p.OJ == "" || p.ProblemID == "" {
				return fmt.Errorf("node %q has an invalid problem", node.ID)
			}
			key := p.OJ + ":" + p.ProblemID
			if problemSeen[key] {
				return fmt.Errorf("node %q has duplicate problem %s", node.ID, key)
			}
			problemSeen[key] = true
		}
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
		for _, child := range node.Children {
			if child == nil {
				return fmt.Errorf("node %q has a nil child", node.ID)
			}
			child.ParentID = node.ID
			if err := walk(child, depth+1); err != nil {
				return err
			}
		}
		return nil
	}
	return walk(tree.Root, 0)
}

// CanonicalJSON produces a deterministic representation for content hashes.
func CanonicalJSON(tree Tree) ([]byte, error) {
	return json.Marshal(tree)
}

func Hash(tree Tree) string {
	body, err := CanonicalJSON(tree)
	if err != nil {
		return ""
	}
	sum := sha256.Sum256(body)
	return hex.EncodeToString(sum[:])
}
