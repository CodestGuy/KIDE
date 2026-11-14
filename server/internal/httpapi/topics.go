package httpapi

import (
	"errors"
	"net/http"
	"strings"

	"kide/server/internal/store"
	"kide/server/internal/topics"
)

type topicSheetResponse struct {
	topics.Sheet
	Solved []string `json:"solved"`
}

type replaceTopicSheetRequest struct {
	Name string      `json:"name"`
	Tree topics.Tree `json:"tree"`
}

func (s *Server) requireAdmin(next http.HandlerFunc) http.HandlerFunc {
	return func(w http.ResponseWriter, r *http.Request) {
		state, ok := r.Context().Value(authStateKey).(authState)
		if !ok {
			writeError(w, http.StatusUnauthorized, "unauthorized", "authentication required")
			return
		}
		if _, allowed := s.adminUserIDs[state.User.ID]; !allowed {
			writeError(w, http.StatusForbidden, "admin_required", "administrator permission required")
			return
		}
		next(w, r)
	}
}

func (s *Server) topicManifest(w http.ResponseWriter, r *http.Request) {
	sheet, err := s.store.GetTopicSheet(r.Context(), r.PathValue("sheetId"))
	if errors.Is(err, store.ErrNotFound) {
		writeError(w, http.StatusNotFound, "topic_sheet_not_found", "topic sheet not found")
		return
	}
	if err != nil {
		s.logger.Printf("load topic sheet manifest failed: %v", err)
		writeError(w, http.StatusInternalServerError, "internal_error", "could not load topic sheet")
		return
	}
	etag := `"` + sheet.ContentHash + "-" + formatVersion(sheet.TreeVersion) + `"`
	if r.Header.Get("If-None-Match") == etag {
		w.WriteHeader(http.StatusNotModified)
		return
	}
	w.Header().Set("ETag", etag)
	w.Header().Set("Cache-Control", "no-cache")
	writeJSON(w, http.StatusOK, map[string]any{
		"id":            sheet.ID,
		"name":          sheet.Name,
		"scope":         sheet.Scope,
		"schemaVersion": sheet.SchemaVersion,
		"treeVersion":   sheet.TreeVersion,
		"contentHash":   sheet.ContentHash,
		"updatedAt":     sheet.UpdatedAt,
	})
}

func (s *Server) getTopicSheet(w http.ResponseWriter, r *http.Request) {
	sheet, err := s.store.GetTopicSheet(r.Context(), r.PathValue("sheetId"))
	if errors.Is(err, store.ErrNotFound) {
		writeError(w, http.StatusNotFound, "topic_sheet_not_found", "topic sheet not found")
		return
	}
	if err != nil {
		s.logger.Printf("load topic sheet failed: %v", err)
		writeError(w, http.StatusInternalServerError, "internal_error", "could not load topic sheet")
		return
	}
	state, _ := r.Context().Value(authStateKey).(authState)
	solved, err := s.store.SolvedProblemKeys(r.Context(), state.User.ID)
	if err != nil {
		s.logger.Printf("load topic sheet progress failed: %v", err)
		writeError(w, http.StatusInternalServerError, "internal_error", "could not load topic progress")
		return
	}
	w.Header().Set("ETag", `"`+sheet.ContentHash+"-"+formatVersion(sheet.TreeVersion)+`"`)
	w.Header().Set("Cache-Control", "no-cache")
	writeJSON(w, http.StatusOK, topicSheetResponse{Sheet: sheet, Solved: solved})
}

func (s *Server) replaceTopicSheet(w http.ResponseWriter, r *http.Request) {
	var request replaceTopicSheetRequest
	if err := s.readJSON(w, r, &request); err != nil {
		writeError(w, http.StatusBadRequest, "invalid_request", "invalid JSON request")
		return
	}
	if strings.TrimSpace(request.Name) == "" {
		request.Name = request.Tree.Name
	}
	updated, err := s.store.ReplaceSystemTopicTree(
		r.Context(), r.PathValue("sheetId"), request.Tree, request.Name)
	if errors.Is(err, store.ErrNotFound) {
		writeError(w, http.StatusNotFound, "topic_sheet_not_found", "topic sheet not found")
		return
	}
	if err != nil {
		writeError(w, http.StatusBadRequest, "invalid_topic_tree", err.Error())
		return
	}
	state, _ := r.Context().Value(authStateKey).(authState)
	solved, err := s.store.SolvedProblemKeys(r.Context(), state.User.ID)
	if err != nil {
		s.logger.Printf("load topic progress after replace failed: %v", err)
		writeError(w, http.StatusInternalServerError, "internal_error", "could not load topic progress")
		return
	}
	writeJSON(w, http.StatusOK, topicSheetResponse{Sheet: updated, Solved: solved})
}

func formatVersion(value int64) string {
	// Avoid pulling strconv into a file that otherwise has no numeric parsing.
	if value == 0 {
		return "0"
	}
	const digits = "0123456789"
	var buf [20]byte
	pos := len(buf)
	for value > 0 {
		pos--
		buf[pos] = digits[value%10]
		value /= 10
	}
	return string(buf[pos:])
}
