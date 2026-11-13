package httpapi

import (
	"crypto/rand"
	"errors"
	"math/big"
	"net/http"
	"time"

	"kide/server/internal/kstars"
	"kide/server/internal/store"
)

type kstarClaimRequest struct {
	OJ             string `json:"oj"`
	ProblemID      string `json:"problem_id"`
	RecordID       string `json:"record_id"`
	Difficulty     *int   `json:"difficulty"`
	ExternalUID    string `json:"external_uid"`
	CatalogVersion string `json:"catalog_version"`
}

type kstarAwardResponse struct {
	NewlyAwarded   bool      `json:"newlyAwarded"`
	OJ             string    `json:"oj"`
	ProblemID      string    `json:"problemId"`
	RecordID       string    `json:"recordId,omitempty"`
	SkinID         string    `json:"skinId"`
	Difficulty     int       `json:"difficulty"`
	Color          string    `json:"color"`
	AcquiredAt     time.Time `json:"acquiredAt"`
	CatalogVersion string    `json:"catalogVersion"`
}

type kstarCollectionResponse struct {
	CatalogVersion string `json:"catalogVersion"`
	Items          []struct {
		SkinID string `json:"skinId"`
		Count  int    `json:"count"`
	} `json:"items"`
}

func (s *Server) claimKStarAward(w http.ResponseWriter, r *http.Request) {
	if !s.solvedLimiter.allow("kstar:" + s.clientIP(r)) {
		retryAfter(w)
		writeError(w, http.StatusTooManyRequests, "rate_limited", "too many k-star requests")
		return
	}
	state, _ := r.Context().Value(authStateKey).(authState)
	var req kstarClaimRequest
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
	if !ok || recordID == "" {
		writeError(w, http.StatusBadRequest, "invalid_record_id", "record id must be 1-20 digits")
		return
	}
	if req.Difficulty == nil || *req.Difficulty < 0 || *req.Difficulty > 8 {
		writeError(w, http.StatusBadRequest, "invalid_difficulty", "difficulty must be between 0 and 8 for luogu")
		return
	}
	externalUID, ok := normalizeExternalUID(req.ExternalUID)
	if !ok {
		writeError(w, http.StatusBadRequest, "invalid_external_uid", "invalid external UID")
		return
	}
	// The client catalog version is diagnostic only.  The server always uses
	// its own compiled official catalog and returns its version, so an older
	// client cannot force an invalid/future skin id.
	roll, err := secureIntn(100)
	if err != nil {
		s.logger.Printf("k-star roll failed: %v", err)
		writeError(w, http.StatusInternalServerError, "internal_error", "could not allocate k-star")
		return
	}
	pick, err := secureIntn(1 << 30)
	if err != nil {
		s.logger.Printf("k-star pick failed: %v", err)
		writeError(w, http.StatusInternalServerError, "internal_error", "could not allocate k-star")
		return
	}
	skin, ok := kstars.Choose(*req.Difficulty, roll, pick)
	if !ok {
		writeError(w, http.StatusInternalServerError, "invalid_catalog", "k-star catalog is not available")
		return
	}
	award, newly, err := s.store.ClaimKStarAward(r.Context(), state.User.ID, oj,
		problemID, recordID, *req.Difficulty, skin.ID, kstars.Version(),
		externalUID)
	if errors.Is(err, store.ErrBindingRequired) {
		writeError(w, http.StatusConflict, "binding_required",
			"bind this OJ account before claiming K-stars")
		return
	}
	if errors.Is(err, store.ErrBindingConflict) {
		writeError(w, http.StatusConflict, "binding_conflict",
			"this OJ account belongs to another KIDE account")
		return
	}
	if err != nil {
		s.logger.Printf("claim k-star failed: %v", err)
		writeError(w, http.StatusInternalServerError, "internal_error", "could not claim k-star")
		return
	}
	color := ""
	if stored, found := kstars.SkinByID(award.SkinID); found {
		color = stored.Color
	}
	writeJSON(w, http.StatusOK, kstarAwardResponse{
		NewlyAwarded:   newly,
		OJ:             award.OJCode,
		ProblemID:      award.ProblemID,
		RecordID:       award.RecordID,
		SkinID:         award.SkinID,
		Difficulty:     award.Difficulty,
		Color:          color,
		AcquiredAt:     award.AcquiredAt,
		CatalogVersion: kstars.Version(),
	})
}

func (s *Server) listKStarCollection(w http.ResponseWriter, r *http.Request) {
	if !s.solvedLimiter.allow("kstar:" + s.clientIP(r)) {
		retryAfter(w)
		writeError(w, http.StatusTooManyRequests, "rate_limited", "too many k-star requests")
		return
	}
	state, _ := r.Context().Value(authStateKey).(authState)
	items, err := s.store.ListKStarCollection(r.Context(), state.User.ID)
	if err != nil {
		s.logger.Printf("list k-star collection failed: %v", err)
		writeError(w, http.StatusInternalServerError, "internal_error", "could not list collection")
		return
	}
	result := kstarCollectionResponse{
		CatalogVersion: kstars.Version(),
		Items: make([]struct {
			SkinID string `json:"skinId"`
			Count  int    `json:"count"`
		}, 0, len(items)),
	}
	for _, item := range items {
		entry := struct {
			SkinID string `json:"skinId"`
			Count  int    `json:"count"`
		}{SkinID: item.SkinID, Count: item.Count}
		result.Items = append(result.Items, entry)
	}
	writeJSON(w, http.StatusOK, result)
}

func (s *Server) listKStarAwards(w http.ResponseWriter, r *http.Request) {
	if !s.solvedLimiter.allow("kstar:" + s.clientIP(r)) {
		retryAfter(w)
		writeError(w, http.StatusTooManyRequests, "rate_limited", "too many k-star requests")
		return
	}
	state, _ := r.Context().Value(authStateKey).(authState)
	items, err := s.store.ListKStarAwards(r.Context(), state.User.ID, 500)
	if err != nil {
		s.logger.Printf("list k-star awards failed: %v", err)
		writeError(w, http.StatusInternalServerError, "internal_error", "could not list awards")
		return
	}
	out := make([]map[string]any, 0, len(items))
	for _, item := range items {
		out = append(out, map[string]any{
			"oj":             item.OJCode,
			"problemId":      item.ProblemID,
			"recordId":       item.RecordID,
			"difficulty":     item.Difficulty,
			"skinId":         item.SkinID,
			"acquiredAt":     item.AcquiredAt,
			"catalogVersion": item.CatalogVersion,
		})
	}
	writeJSON(w, http.StatusOK, map[string]any{
		"catalogVersion": kstars.Version(),
		"items":          out,
	})
}

func secureIntn(max int) (int, error) {
	if max <= 0 {
		return 0, errors.New("invalid random bound")
	}
	value, err := rand.Int(rand.Reader, big.NewInt(int64(max)))
	if err != nil {
		return 0, err
	}
	return int(value.Int64()), nil
}
