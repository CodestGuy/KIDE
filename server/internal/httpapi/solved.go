package httpapi

import (
	"encoding/base64"
	"errors"
	"net/http"
	"strconv"
	"strings"
	"time"

	"kide/server/internal/store"
)

type solvedUploadRequest struct {
	OJ          string `json:"oj"`
	ProblemID   string `json:"problem_id"`
	RecordID    string `json:"record_id"`
	Difficulty  *int   `json:"difficulty"`
	ExternalUID string `json:"external_uid"`
}

type solvedItemResponse struct {
	OJ         string    `json:"oj"`
	ProblemID  string    `json:"problem_id"`
	Difficulty *int      `json:"difficulty"`
	AcceptedAt time.Time `json:"accepted_at"`
}

type solvedListResponse struct {
	Items      []solvedItemResponse `json:"items"`
	NextCursor *string              `json:"next_cursor"`
}

func (s *Server) recordSolvedProblem(w http.ResponseWriter, r *http.Request) {
	if !s.solvedLimiter.allow("solved:" + s.clientIP(r)) {
		retryAfter(w)
		writeError(w, http.StatusTooManyRequests, "rate_limited", "too many solved-problem requests")
		return
	}
	state, _ := r.Context().Value(authStateKey).(authState)
	var req solvedUploadRequest
	if err := s.readJSON(w, r, &req); err != nil {
		writeError(w, http.StatusBadRequest, "invalid_request", "invalid JSON request")
		return
	}
	oj, problemID, ok := normalizeOJProblem(req.OJ, req.ProblemID)
	if !ok {
		writeError(w, http.StatusBadRequest, "invalid_problem", "invalid oj or problem id")
		return
	}
	recordID, ok := normalizeRecordID(req.RecordID)
	if !ok {
		writeError(w, http.StatusBadRequest, "invalid_record_id", "record id must be 1-20 digits")
		return
	}
	if req.Difficulty != nil {
		if oj != "luogu" || *req.Difficulty < 0 || *req.Difficulty > 8 {
			writeError(w, http.StatusBadRequest, "invalid_difficulty", "difficulty must be between 0 and 8 for luogu")
			return
		}
	}
	externalUID := ""
	if strings.TrimSpace(req.ExternalUID) != "" {
		var ok bool
		externalUID, ok = normalizeExternalUID(req.ExternalUID)
		if !ok {
			writeError(w, http.StatusBadRequest, "invalid_external_uid", "invalid external UID")
			return
		}
	}
	item, created, err := s.store.RecordBoundSolvedProblem(
		r.Context(), state.User.ID, oj, problemID, recordID, req.Difficulty,
		externalUID)
	if errors.Is(err, store.ErrBindingRequired) {
		writeError(w, http.StatusConflict, "binding_required",
			"bind this OJ account before recording K-stars")
		return
	}
	if errors.Is(err, store.ErrBindingConflict) {
		writeError(w, http.StatusConflict, "binding_conflict",
			"this OJ account belongs to another KIDE account")
		return
	}
	if err != nil {
		s.logger.Printf("record solved problem failed: %v", err)
		writeError(w, http.StatusInternalServerError, "internal_error", "could not record solved problem")
		return
	}
	status := http.StatusOK
	if created {
		status = http.StatusCreated
	}
	writeJSON(w, status, map[string]any{
		"created": created,
		"item":    solvedItem(item),
	})
}

func (s *Server) listSolvedProblems(w http.ResponseWriter, r *http.Request) {
	if !s.solvedLimiter.allow("solved:" + s.clientIP(r)) {
		retryAfter(w)
		writeError(w, http.StatusTooManyRequests, "rate_limited", "too many solved-problem requests")
		return
	}
	state, _ := r.Context().Value(authStateKey).(authState)
	limit := 200
	if raw := strings.TrimSpace(r.URL.Query().Get("limit")); raw != "" {
		value, err := strconv.Atoi(raw)
		if err != nil || value < 1 || value > 500 {
			writeError(w, http.StatusBadRequest, "invalid_limit", "limit must be between 1 and 500")
			return
		}
		limit = value
	}
	var after *store.SolvedCursor
	if raw := strings.TrimSpace(r.URL.Query().Get("cursor")); raw != "" {
		cursor, ok := decodeSolvedCursor(raw)
		if !ok {
			writeError(w, http.StatusBadRequest, "invalid_cursor", "invalid solved-problem cursor")
			return
		}
		after = &cursor
	}
	items, hasMore, err := s.store.ListSolvedProblems(r.Context(), state.User.ID, limit, after)
	if err != nil {
		s.logger.Printf("list solved problems failed: %v", err)
		writeError(w, http.StatusInternalServerError, "internal_error", "could not list solved problems")
		return
	}
	result := solvedListResponse{Items: make([]solvedItemResponse, 0, len(items))}
	for _, item := range items {
		result.Items = append(result.Items, solvedItem(item))
	}
	if hasMore && len(items) > 0 {
		cursor := encodeSolvedCursor(store.SolvedCursor{
			AcceptedAt: items[len(items)-1].AcceptedAt,
			OJCode:     items[len(items)-1].OJCode,
			ProblemID:  items[len(items)-1].ProblemID,
		})
		result.NextCursor = &cursor
	}
	writeJSON(w, http.StatusOK, result)
}

func solvedItem(item store.SolvedProblem) solvedItemResponse {
	return solvedItemResponse{
		OJ:         item.OJCode,
		ProblemID:  item.ProblemID,
		Difficulty: item.Difficulty,
		AcceptedAt: item.AcceptedAt,
	}
}

// normalizeOJProblem canonicalises only the OJ we currently support.  Future
// OJs must add their own ID rules and difficulty validators rather than
// borrowing Luogu's 0-8 scale.
func normalizeOJProblem(rawOJ, rawProblem string) (string, string, bool) {
	oj := strings.ToLower(strings.TrimSpace(rawOJ))
	if oj != "luogu" {
		return "", "", false
	}
	problem := strings.ToUpper(strings.TrimSpace(rawProblem))
	if len(problem) < 2 || len(problem) > 64 {
		return "", "", false
	}
	if !(problem[0] >= 'A' && problem[0] <= 'Z') {
		return "", "", false
	}
	hasDigit := false
	for i := 0; i < len(problem); i++ {
		ch := problem[i]
		if ch >= '0' && ch <= '9' {
			hasDigit = true
			continue
		}
		// RemoteJudge IDs such as AT_abc123_a are valid Luogu problem IDs.
		if (ch < 'A' || ch > 'Z') && ch != '_' && ch != '-' {
			return "", "", false
		}
	}
	if !hasDigit {
		return "", "", false
	}
	return oj, problem, true
}

func normalizeRecordID(raw string) (string, bool) {
	value := strings.TrimSpace(raw)
	if value == "" {
		return "", true
	}
	if len(value) > 20 {
		return "", false
	}
	for i := 0; i < len(value); i++ {
		if value[i] < '0' || value[i] > '9' {
			return "", false
		}
	}
	return value, true
}

func encodeSolvedCursor(cursor store.SolvedCursor) string {
	raw := cursor.AcceptedAt.UTC().Format(time.RFC3339Nano) + "\n" +
		cursor.OJCode + "\n" + cursor.ProblemID
	return base64.RawURLEncoding.EncodeToString([]byte(raw))
}

func decodeSolvedCursor(raw string) (store.SolvedCursor, bool) {
	decoded, err := base64.RawURLEncoding.DecodeString(raw)
	if err != nil {
		return store.SolvedCursor{}, false
	}
	parts := strings.SplitN(string(decoded), "\n", 3)
	if len(parts) != 3 || parts[1] == "" || parts[2] == "" {
		return store.SolvedCursor{}, false
	}
	acceptedAt, err := time.Parse(time.RFC3339Nano, parts[0])
	if err != nil {
		return store.SolvedCursor{}, false
	}
	return store.SolvedCursor{
		AcceptedAt: acceptedAt,
		OJCode:     parts[1],
		ProblemID:  parts[2],
	}, true
}
