package httpapi

import (
	"errors"
	"net/http"
	"strings"

	"kide/server/internal/store"
)

type bindingResponse struct {
	Bound          bool   `json:"bound"`
	OwnedByCurrent bool   `json:"owned_by_current"`
	ExternalUID    string `json:"external_uid,omitempty"`
	Created        bool   `json:"created,omitempty"`
}

type bindingRequest struct {
	OJ          string `json:"oj"`
	ExternalUID string `json:"external_uid"`
}

type ojSolvedBatchItemRequest struct {
	ProblemID  string `json:"problem_id"`
	Difficulty *int   `json:"difficulty"`
}

type ojSolvedBatchRequest struct {
	OJ          string                     `json:"oj"`
	ExternalUID string                     `json:"external_uid"`
	Items       []ojSolvedBatchItemRequest `json:"items"`
}

type ojSolvedBatchResponse struct {
	Received int `json:"received"`
	Added    int `json:"added"`
	Existing int `json:"existing"`
	Total    int `json:"total"`
}

func normalizeOJCode(raw string) (string, bool) {
	oj := strings.ToLower(strings.TrimSpace(raw))
	if oj != "luogu" {
		return "", false
	}
	return oj, true
}

func normalizeExternalUID(raw string) (string, bool) {
	value := strings.TrimSpace(raw)
	if value == "" || len(value) > 20 {
		return "", false
	}
	for i := 0; i < len(value); i++ {
		if value[i] < '0' || value[i] > '9' {
			return "", false
		}
	}
	if value[0] == '0' {
		return "", false
	}
	return value, true
}

func (s *Server) checkOJBinding(w http.ResponseWriter, r *http.Request) {
	if !s.solvedLimiter.allow("solved:" + s.clientIP(r)) {
		retryAfter(w)
		writeError(w, http.StatusTooManyRequests, "rate_limited", "too many requests")
		return
	}
	state, _ := r.Context().Value(authStateKey).(authState)
	oj, ok := normalizeOJCode(r.PathValue("oj"))
	if !ok {
		writeError(w, http.StatusBadRequest, "invalid_oj", "unsupported OJ")
		return
	}
	uid, ok := normalizeExternalUID(r.PathValue("uid"))
	if !ok {
		writeError(w, http.StatusBadRequest, "invalid_external_uid", "invalid external UID")
		return
	}
	binding, err := s.store.FindOJAccountBinding(r.Context(), oj, uid)
	if errors.Is(err, store.ErrNotFound) {
		writeJSON(w, http.StatusOK, bindingResponse{Bound: false, ExternalUID: uid})
		return
	}
	if err != nil {
		s.logger.Printf("check OJ binding failed: %v", err)
		writeError(w, http.StatusInternalServerError, "internal_error", "could not check binding")
		return
	}
	writeJSON(w, http.StatusOK, bindingResponse{
		Bound:          true,
		OwnedByCurrent: binding.UserID == state.User.ID,
		ExternalUID:    binding.ExternalUID,
	})
}

func (s *Server) claimOJBinding(w http.ResponseWriter, r *http.Request) {
	if !s.solvedLimiter.allow("solved:" + s.clientIP(r)) {
		retryAfter(w)
		writeError(w, http.StatusTooManyRequests, "rate_limited", "too many requests")
		return
	}
	state, _ := r.Context().Value(authStateKey).(authState)
	var req bindingRequest
	if err := s.readJSON(w, r, &req); err != nil {
		writeError(w, http.StatusBadRequest, "invalid_request", "invalid JSON request")
		return
	}
	oj, ok := normalizeOJCode(req.OJ)
	if !ok {
		writeError(w, http.StatusBadRequest, "invalid_oj", "unsupported OJ")
		return
	}
	uid, ok := normalizeExternalUID(req.ExternalUID)
	if !ok {
		writeError(w, http.StatusBadRequest, "invalid_external_uid", "invalid external UID")
		return
	}
	binding, created, err := s.store.ClaimOJAccountBinding(
		r.Context(), state.User.ID, oj, uid)
	if errors.Is(err, store.ErrBindingConflict) {
		writeError(w, http.StatusConflict, "binding_conflict",
			"this OJ account is already bound to another KIDE account")
		return
	}
	if err != nil {
		s.logger.Printf("claim OJ binding failed: %v", err)
		writeError(w, http.StatusInternalServerError, "internal_error", "could not bind OJ account")
		return
	}
	status := http.StatusOK
	if created {
		status = http.StatusCreated
	}
	writeJSON(w, status, bindingResponse{
		Bound:          true,
		OwnedByCurrent: true,
		ExternalUID:    binding.ExternalUID,
		Created:        created,
	})
}

func (s *Server) uploadOJSolvedBatch(w http.ResponseWriter, r *http.Request) {
	if !s.solvedLimiter.allow("solved:" + s.clientIP(r)) {
		retryAfter(w)
		writeError(w, http.StatusTooManyRequests, "rate_limited", "too many requests")
		return
	}
	state, _ := r.Context().Value(authStateKey).(authState)
	var req ojSolvedBatchRequest
	if err := s.readJSON(w, r, &req); err != nil {
		writeError(w, http.StatusBadRequest, "invalid_request", "invalid JSON request")
		return
	}
	oj, ok := normalizeOJCode(req.OJ)
	if !ok {
		writeError(w, http.StatusBadRequest, "invalid_oj", "unsupported OJ")
		return
	}
	uid, ok := normalizeExternalUID(req.ExternalUID)
	if !ok {
		writeError(w, http.StatusBadRequest, "invalid_external_uid", "invalid external UID")
		return
	}
	if len(req.Items) == 0 || len(req.Items) > 500 {
		writeError(w, http.StatusBadRequest, "invalid_batch",
			"items must contain between 1 and 500 entries")
		return
	}
	seen := make(map[string]int, len(req.Items))
	items := make([]store.OJSolvedBatchItem, 0, len(req.Items))
	for _, raw := range req.Items {
		_, problem, ok := normalizeOJProblem(oj, raw.ProblemID)
		if !ok {
			writeError(w, http.StatusBadRequest, "invalid_problem", "invalid problem id")
			return
		}
		if raw.Difficulty == nil || *raw.Difficulty < 0 || *raw.Difficulty > 8 {
			writeError(w, http.StatusBadRequest, "invalid_difficulty",
				"difficulty must be between 0 and 8 for luogu")
			return
		}
		if previous, exists := seen[problem]; exists {
			if previous != *raw.Difficulty {
				writeError(w, http.StatusBadRequest, "conflicting_difficulty",
					"duplicate problem has conflicting difficulty")
				return
			}
			continue
		}
		seen[problem] = *raw.Difficulty
		difficulty := *raw.Difficulty
		items = append(items, store.OJSolvedBatchItem{
			ProblemID:  problem,
			Difficulty: &difficulty,
		})
	}
	result, err := s.store.UpsertOJSolvedBatch(
		r.Context(), state.User.ID, oj, uid, items)
	if errors.Is(err, store.ErrBindingRequired) {
		writeError(w, http.StatusConflict, "binding_required",
			"bind this OJ account before syncing solved problems")
		return
	}
	if errors.Is(err, store.ErrBindingConflict) {
		writeError(w, http.StatusConflict, "binding_conflict",
			"this OJ account belongs to another KIDE account")
		return
	}
	if err != nil {
		s.logger.Printf("upload OJ solved batch failed: %v", err)
		writeError(w, http.StatusInternalServerError, "internal_error",
			"could not store solved batch")
		return
	}
	writeJSON(w, http.StatusOK, ojSolvedBatchResponse{
		Received: result.Received,
		Added:    result.Added,
		Existing: result.Existing,
		Total:    result.Added + result.Existing,
	})
}
