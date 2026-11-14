package topics

import "testing"

func sampleTree() Tree {
	return Tree{
		ID:   "csp-j",
		Name: "CSP-J",
		Root: &Node{
			ID: "csp-j", Name: "CSP-J", SortOrder: 0,
			Problems: []Problem{{OJ: "luogu", ProblemID: "P1001"}},
			Children: []*Node{
				{ID: "graph", Name: "图论", SortOrder: 0,
					Problems: []Problem{{OJ: "luogu", ProblemID: "P1002"}}},
				{ID: "dp", Name: "动态规划", SortOrder: 1,
					Problems: []Problem{{OJ: "luogu", ProblemID: "P1003"}}},
			},
		},
	}
}

func TestValidateAndHash(t *testing.T) {
	tree := sampleTree()
	if err := Validate(tree); err != nil {
		t.Fatalf("valid tree rejected: %v", err)
	}
	if tree.Root.Children[0].ParentID != "csp-j" {
		t.Fatalf("parent id not assigned")
	}
	first := Hash(tree)
	secondTree := sampleTree()
	if err := Validate(secondTree); err != nil {
		t.Fatalf("second valid tree rejected: %v", err)
	}
	second := Hash(secondTree)
	if first == "" || first != second {
		t.Fatalf("hash is not deterministic: %q %q", first, second)
	}
}

func TestRejectsDuplicateAndInvalidProblem(t *testing.T) {
	tree := sampleTree()
	tree.Root.Children = append(tree.Root.Children,
		&Node{ID: "graph", Name: "duplicate"})
	if err := Validate(tree); err == nil {
		t.Fatal("duplicate node accepted")
	}

	tree = sampleTree()
	tree.Root.Problems = append(tree.Root.Problems,
		Problem{OJ: "", ProblemID: ""})
	if err := Validate(tree); err == nil {
		t.Fatal("invalid problem accepted")
	}
}

func TestParseTree(t *testing.T) {
	raw := []byte(`{
		"tree": {
			"id": "csp-j",
			"name": "CSP-J",
			"root": {
				"id": "csp-j",
				"name": "CSP-J",
				"problems": [{"oj":"luogu","problemId":"P1001"}],
				"children": []
			}
		}
	}`)
	tree, err := ParseTree(raw)
	if err != nil {
		t.Fatalf("parse: %v", err)
	}
	if tree.Root == nil || tree.Root.ID != "csp-j" {
		t.Fatal("root missing")
	}
	if len(Hash(tree)) != 64 {
		t.Fatal("unexpected hash length")
	}
}
