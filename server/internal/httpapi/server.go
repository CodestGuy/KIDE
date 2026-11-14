package httpapi

import (
	"context"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"log"
	"net"
	"net/http"
	"os"
	"strings"
	"sync"
	"time"

	"kide/server/internal/auth"
	"kide/server/internal/store"
)

type Server struct {
	store           *store.Store
	sessionTTL      time.Duration
	maxBody         int64
	logger          *log.Logger
	loginLimiter    *ipLimiter
	registerLimiter *ipLimiter
	usernameLimiter *ipLimiter
	solvedLimiter   *ipLimiter
	trustedProxies  []*net.IPNet
	hashSlots       chan struct{}
	dummyHash       string
	adminUserIDs    map[string]struct{}
}

type authState struct {
	User      store.User
	TokenHash []byte
}

type ctxKey int

const authStateKey ctxKey = 1

func New(st *store.Store, sessionTTL time.Duration, maxBody int64, logger *log.Logger) *Server {
	dummy, err := auth.HashPassword("kide-dummy-password-not-used-for-login")
	if err != nil {
		dummy = ""
	}
	return &Server{
		store:           st,
		sessionTTL:      sessionTTL,
		maxBody:         maxBody,
		logger:          logger,
		loginLimiter:    newIPLimiter(10, time.Minute),
		registerLimiter: newIPLimiter(5, time.Minute),
		usernameLimiter: newIPLimiter(8, time.Minute),
		solvedLimiter:   newIPLimiter(120, time.Minute),
		trustedProxies:  parseTrustedProxies(os.Getenv("KIDE_TRUSTED_PROXY_CIDRS")),
		hashSlots:       make(chan struct{}, 2),
		dummyHash:       dummy,
		adminUserIDs:    parseAdminUserIDs(os.Getenv("KIDE_ADMIN_USER_IDS")),
	}
}

func parseAdminUserIDs(raw string) map[string]struct{} {
	result := make(map[string]struct{})
	for _, item := range strings.Split(raw, ",") {
		value := strings.TrimSpace(item)
		if value != "" {
			result[value] = struct{}{}
		}
	}
	return result
}

func (s *Server) Handler() http.Handler {
	mux := http.NewServeMux()
	mux.HandleFunc("GET /healthz", s.health)
	mux.HandleFunc("POST /v1/auth/register", s.register)
	mux.HandleFunc("POST /v1/auth/login", s.login)
	mux.HandleFunc("GET /v1/auth/me", s.requireAuth(s.me))
	mux.HandleFunc("POST /v1/auth/logout", s.requireAuth(s.logout))
	mux.HandleFunc("GET /v1/account/data", s.requireAuth(s.getData))
	mux.HandleFunc("PUT /v1/account/data", s.requireAuth(s.putData))
	mux.HandleFunc("POST /v1/me/solved-problems", s.requireAuth(s.recordSolvedProblem))
	mux.HandleFunc("GET /v1/me/solved-problems", s.requireAuth(s.listSolvedProblems))
	mux.HandleFunc("GET /v1/oj/bindings/{oj}/{uid}", s.requireAuth(s.checkOJBinding))
	mux.HandleFunc("POST /v1/oj/bindings", s.requireAuth(s.claimOJBinding))
	mux.HandleFunc("POST /v1/oj/solved-batches", s.requireAuth(s.uploadOJSolvedBatch))
	mux.HandleFunc("POST /v1/kstars/claim", s.requireAuth(s.claimKStarAward))
	mux.HandleFunc("GET /v1/kstars/collection", s.requireAuth(s.listKStarCollection))
	mux.HandleFunc("GET /v1/kstars/awards", s.requireAuth(s.listKStarAwards))
	mux.HandleFunc("GET /v1/topic-sheets/{sheetId}/manifest",
		s.requireAuth(s.topicManifest))
	mux.HandleFunc("GET /v1/topic-sheets/{sheetId}",
		s.requireAuth(s.getTopicSheet))
	mux.HandleFunc("PUT /v1/admin/topic-sheets/{sheetId}",
		s.requireAuth(s.requireAdmin(s.replaceTopicSheet)))
	return s.common(mux)
}

func (s *Server) health(w http.ResponseWriter, r *http.Request) {
	ctx, cancel := context.WithTimeout(r.Context(), 3*time.Second)
	defer cancel()
	if err := s.store.Ping(ctx); err != nil {
		s.logger.Printf("health database check failed: %v", err)
		writeError(w, http.StatusServiceUnavailable, "database_unavailable", "database is not ready")
		return
	}
	writeJSON(w, http.StatusOK, map[string]any{"status": "ok"})
}

type authRequest struct {
	Username string `json:"username"`
	Email    string `json:"email"`
	Password string `json:"password"`
}

type userResponse struct {
	ID            string    `json:"id"`
	Username      string    `json:"username"`
	Email         string    `json:"email"`
	EmailVerified bool      `json:"emailVerified"`
	CreatedAt     time.Time `json:"createdAt"`
}

type authResponse struct {
	Token     string       `json:"token"`
	ExpiresAt time.Time    `json:"expiresAt"`
	User      userResponse `json:"user"`
}

func (s *Server) register(w http.ResponseWriter, r *http.Request) {
	if !s.registerLimiter.allow(s.clientIP(r)) {
		retryAfter(w)
		writeError(w, http.StatusTooManyRequests, "rate_limited", "too many registration attempts")
		return
	}
	var req authRequest
	if err := s.readJSON(w, r, &req); err != nil {
		writeError(w, http.StatusBadRequest, "invalid_request", "invalid JSON request")
		return
	}
	username, normalized, ok := normalizeUsername(req.Username)
	if !ok {
		writeError(w, http.StatusBadRequest, "invalid_username", "username must be 3-32 ASCII letters, digits, '.', '_' or '-', and start with a letter or digit")
		return
	}
	email, emailNormalized, ok := normalizeEmail(req.Email)
	if !ok {
		writeError(w, http.StatusBadRequest, "invalid_email", "a valid email address is required")
		return
	}
	if !validPassword(req.Password) {
		writeError(w, http.StatusBadRequest, "invalid_password", "password must be 8-128 bytes")
		return
	}
	hash, err := s.hashPassword(req.Password)
	if err != nil {
		writeError(w, http.StatusServiceUnavailable, "busy", "authentication service is busy")
		return
	}
	user, err := s.store.CreateUser(r.Context(), username, normalized, email, emailNormalized, hash)
	if errors.Is(err, store.ErrUserExists) {
		writeError(w, http.StatusConflict, "username_taken", "username is already registered")
		return
	}
	if err != nil {
		s.logger.Printf("create user failed: %v", err)
		writeError(w, http.StatusInternalServerError, "internal_error", "could not create account")
		return
	}
	// Registration deliberately returns no session.  The user must perform a
	// real login, which makes the success animation trigger unambiguous.
	writeJSON(w, http.StatusCreated, map[string]any{"user": userResponse{
		ID: user.ID, Username: user.Username, Email: user.Email,
		EmailVerified: user.EmailVerified, CreatedAt: user.CreatedAt,
	}})
}

func (s *Server) login(w http.ResponseWriter, r *http.Request) {
	if !s.loginLimiter.allow(s.clientIP(r)) {
		retryAfter(w)
		writeError(w, http.StatusTooManyRequests, "rate_limited", "too many authentication attempts")
		return
	}
	var req authRequest
	if err := s.readJSON(w, r, &req); err != nil {
		writeError(w, http.StatusBadRequest, "invalid_request", "invalid JSON request")
		return
	}
	_, normalized, ok := normalizeUsername(req.Username)
	if !ok || !validPassword(req.Password) {
		writeError(w, http.StatusUnauthorized, "invalid_credentials", "invalid username or password")
		return
	}
	if !s.usernameLimiter.allow("username:" + normalized) {
		retryAfter(w)
		writeError(w, http.StatusTooManyRequests, "rate_limited", "too many authentication attempts for this account")
		return
	}
	record, err := s.store.FindUser(r.Context(), normalized)
	if errors.Is(err, store.ErrNotFound) {
		// Keep the not-found path computationally similar to a bad password.
		s.verifyPassword(s.dummyHash, req.Password)
		writeError(w, http.StatusUnauthorized, "invalid_credentials", "invalid username or password")
		return
	}
	if err != nil {
		s.logger.Printf("find user failed: %v", err)
		writeError(w, http.StatusInternalServerError, "internal_error", "could not authenticate")
		return
	}
	if !s.verifyPassword(record.PasswordHash, req.Password) {
		writeError(w, http.StatusUnauthorized, "invalid_credentials", "invalid username or password")
		return
	}
	s.issueSession(w, r, record.User, http.StatusOK)
}

func (s *Server) issueSession(w http.ResponseWriter, r *http.Request, user store.User, status int) {
	token, tokenHash, err := auth.NewToken()
	if err != nil {
		s.logger.Printf("create token failed: %v", err)
		writeError(w, http.StatusInternalServerError, "internal_error", "could not create session")
		return
	}
	expiresAt := time.Now().UTC().Add(s.sessionTTL)
	if err := s.store.CreateSession(r.Context(), user.ID, tokenHash, expiresAt); err != nil {
		s.logger.Printf("create session failed: %v", err)
		writeError(w, http.StatusInternalServerError, "internal_error", "could not create session")
		return
	}
	writeJSON(w, status, authResponse{
		Token:     token,
		ExpiresAt: expiresAt,
		User: userResponse{
			ID:            user.ID,
			Username:      user.Username,
			Email:         user.Email,
			EmailVerified: user.EmailVerified,
			CreatedAt:     user.CreatedAt,
		},
	})
}

func (s *Server) me(w http.ResponseWriter, r *http.Request) {
	state, _ := r.Context().Value(authStateKey).(authState)
	writeJSON(w, http.StatusOK, map[string]any{
		"user": userResponse{
			ID:            state.User.ID,
			Username:      state.User.Username,
			Email:         state.User.Email,
			EmailVerified: state.User.EmailVerified,
			CreatedAt:     state.User.CreatedAt,
		},
	})
}

func (s *Server) logout(w http.ResponseWriter, r *http.Request) {
	state, _ := r.Context().Value(authStateKey).(authState)
	if err := s.store.DeleteSession(r.Context(), state.TokenHash); err != nil {
		s.logger.Printf("delete session failed: %v", err)
		writeError(w, http.StatusInternalServerError, "internal_error", "could not close session")
		return
	}
	w.WriteHeader(http.StatusNoContent)
}

func (s *Server) getData(w http.ResponseWriter, r *http.Request) {
	state, _ := r.Context().Value(authStateKey).(authState)
	payload, updatedAt, err := s.store.GetData(r.Context(), state.User.ID)
	if err != nil {
		s.logger.Printf("read user data failed: %v", err)
		writeError(w, http.StatusInternalServerError, "internal_error", "could not read account data")
		return
	}
	writeJSON(w, http.StatusOK, map[string]any{
		"data":      json.RawMessage(payload),
		"updatedAt": updatedAt,
	})
}

func (s *Server) putData(w http.ResponseWriter, r *http.Request) {
	state, _ := r.Context().Value(authStateKey).(authState)
	body, err := io.ReadAll(http.MaxBytesReader(w, r.Body, s.maxBody))
	if err != nil {
		writeError(w, http.StatusRequestEntityTooLarge, "payload_too_large", "account data is too large")
		return
	}
	if len(body) == 0 || !json.Valid(body) {
		writeError(w, http.StatusBadRequest, "invalid_request", "account data must be valid JSON")
		return
	}
	updatedAt, err := s.store.SetData(r.Context(), state.User.ID, body)
	if err != nil {
		s.logger.Printf("write user data failed: %v", err)
		writeError(w, http.StatusInternalServerError, "internal_error", "could not save account data")
		return
	}
	writeJSON(w, http.StatusOK, map[string]any{"updatedAt": updatedAt})
}

func (s *Server) requireAuth(next http.HandlerFunc) http.HandlerFunc {
	return func(w http.ResponseWriter, r *http.Request) {
		header := r.Header.Get("Authorization")
		parts := strings.Fields(header)
		if len(parts) != 2 || !strings.EqualFold(parts[0], "Bearer") {
			unauthorized(w)
			return
		}
		hash, err := auth.HashToken(parts[1])
		if err != nil {
			unauthorized(w)
			return
		}
		user, err := s.store.SessionUser(r.Context(), hash)
		if errors.Is(err, store.ErrNotFound) {
			unauthorized(w)
			return
		}
		if err != nil {
			s.logger.Printf("session lookup failed: %v", err)
			writeError(w, http.StatusInternalServerError, "internal_error", "could not validate session")
			return
		}
		ctx := context.WithValue(r.Context(), authStateKey, authState{
			User:      user,
			TokenHash: hash,
		})
		next(w, r.WithContext(ctx))
	}
}

func unauthorized(w http.ResponseWriter) {
	w.Header().Set("WWW-Authenticate", "Bearer")
	writeError(w, http.StatusUnauthorized, "unauthorized", "valid bearer token required")
}

func (s *Server) readJSON(w http.ResponseWriter, r *http.Request, dst any) error {
	if !strings.HasPrefix(strings.ToLower(r.Header.Get("Content-Type")), "application/json") {
		return fmt.Errorf("content type must be application/json")
	}
	r.Body = http.MaxBytesReader(w, r.Body, s.maxBody)
	dec := json.NewDecoder(r.Body)
	dec.DisallowUnknownFields()
	if err := dec.Decode(dst); err != nil {
		return err
	}
	var extra any
	if err := dec.Decode(&extra); err != io.EOF {
		return fmt.Errorf("trailing JSON data")
	}
	return nil
}

func (s *Server) hashPassword(password string) (string, error) {
	select {
	case s.hashSlots <- struct{}{}:
		defer func() { <-s.hashSlots }()
		return auth.HashPassword(password)
	case <-time.After(8 * time.Second):
		return "", errors.New("password hashing busy")
	}
}

func (s *Server) verifyPassword(encoded, password string) bool {
	select {
	case s.hashSlots <- struct{}{}:
		defer func() { <-s.hashSlots }()
		return auth.VerifyPassword(encoded, password)
	case <-time.After(8 * time.Second):
		return false
	}
}

func normalizeUsername(raw string) (string, string, bool) {
	if len(raw) < 3 || len(raw) > 32 || strings.TrimSpace(raw) != raw {
		return "", "", false
	}
	first := raw[0]
	if !((first >= 'A' && first <= 'Z') || (first >= 'a' && first <= 'z') || (first >= '0' && first <= '9')) {
		return "", "", false
	}
	for i := 0; i < len(raw); i++ {
		ch := raw[i]
		if !((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
			(ch >= '0' && ch <= '9') || ch == '.' || ch == '_' || ch == '-') {
			return "", "", false
		}
	}
	return raw, strings.ToLower(raw), true
}

func validPassword(password string) bool {
	return len(password) >= 8 && len(password) <= 128
}

func (s *Server) common(next http.Handler) http.Handler {
	return http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		w.Header().Set("Cache-Control", "no-store")
		w.Header().Set("X-Content-Type-Options", "nosniff")
		w.Header().Set("X-Frame-Options", "DENY")
		w.Header().Set("Referrer-Policy", "no-referrer")
		rec := &statusRecorder{ResponseWriter: w, status: http.StatusOK}
		start := time.Now()
		defer func() {
			if recovered := recover(); recovered != nil {
				s.logger.Printf("panic handling %s %s: %v", r.Method, r.URL.Path, recovered)
				writeError(rec, http.StatusInternalServerError, "internal_error", "internal server error")
			}
			s.logger.Printf("%s %s %d %s", r.Method, r.URL.Path, rec.status, time.Since(start).Round(time.Millisecond))
		}()
		next.ServeHTTP(rec, r)
	})
}

type statusRecorder struct {
	http.ResponseWriter
	status int
}

func (r *statusRecorder) WriteHeader(status int) {
	r.status = status
	r.ResponseWriter.WriteHeader(status)
}

func writeJSON(w http.ResponseWriter, status int, value any) {
	w.Header().Set("Content-Type", "application/json; charset=utf-8")
	w.WriteHeader(status)
	_ = json.NewEncoder(w).Encode(value)
}

func writeError(w http.ResponseWriter, status int, code, message string) {
	writeJSON(w, status, map[string]any{
		"error": map[string]string{"code": code, "message": message},
	})
}

func normalizeEmail(raw string) (string, string, bool) {
	email := strings.TrimSpace(raw)
	if email == "" || len(email) > 254 || strings.ContainsAny(email, " \t\r\n") {
		return "", "", false
	}
	if strings.Count(email, "@") != 1 {
		return "", "", false
	}
	at := strings.IndexByte(email, '@')
	local, domain := email[:at], email[at+1:]
	if len(local) == 0 || len(local) > 64 || len(domain) == 0 || len(domain) > 253 {
		return "", "", false
	}
	if local[0] == '.' || local[len(local)-1] == '.' || strings.Contains(local, "..") {
		return "", "", false
	}
	for i := 0; i < len(local); i++ {
		ch := local[i]
		if (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
			(ch >= '0' && ch <= '9') ||
			strings.ContainsRune("!#$%&'*+/=?^_`{|}~.-", rune(ch)) {
			continue
		}
		return "", "", false
	}
	if domain[0] == '.' || domain[len(domain)-1] == '.' || strings.Contains(domain, "..") ||
		!strings.Contains(domain, ".") {
		return "", "", false
	}
	labels := strings.Split(domain, ".")
	for _, label := range labels {
		if len(label) == 0 || len(label) > 63 || label[0] == '-' || label[len(label)-1] == '-' {
			return "", "", false
		}
		for i := 0; i < len(label); i++ {
			ch := label[i]
			if !((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
				(ch >= '0' && ch <= '9') || ch == '-') {
				return "", "", false
			}
		}
	}
	tld := labels[len(labels)-1]
	if len(tld) < 2 {
		return "", "", false
	}
	for i := 0; i < len(tld); i++ {
		if !((tld[i] >= 'A' && tld[i] <= 'Z') || (tld[i] >= 'a' && tld[i] <= 'z')) {
			return "", "", false
		}
	}
	return email, strings.ToLower(email), true
}

func parseTrustedProxies(raw string) []*net.IPNet {
	if strings.TrimSpace(raw) == "" {
		raw = "172.16.0.0/12,127.0.0.0/8,::1/128"
	}
	var out []*net.IPNet
	for _, value := range strings.Split(raw, ",") {
		value = strings.TrimSpace(value)
		if value == "" {
			continue
		}
		if _, network, err := net.ParseCIDR(value); err == nil {
			out = append(out, network)
		}
	}
	return out
}

func (s *Server) clientIP(r *http.Request) string {
	host, _, err := net.SplitHostPort(r.RemoteAddr)
	if err != nil {
		host = r.RemoteAddr
	}
	remote := net.ParseIP(host)
	trusted := false
	if remote != nil {
		for _, network := range s.trustedProxies {
			if network.Contains(remote) {
				trusted = true
				break
			}
		}
	}
	if trusted {
		if forwarded := r.Header.Get("X-Forwarded-For"); forwarded != "" {
			first := strings.TrimSpace(strings.Split(forwarded, ",")[0])
			if net.ParseIP(first) != nil {
				return first
			}
		}
	}
	return host
}

func retryAfter(w http.ResponseWriter) {
	w.Header().Set("Retry-After", "60")
}

type ipLimiter struct {
	mu      sync.Mutex
	limit   float64
	window  time.Duration
	buckets map[string]*bucket
}

type bucket struct {
	tokens float64
	last   time.Time
}

func newIPLimiter(limit int, window time.Duration) *ipLimiter {
	return &ipLimiter{
		limit:   float64(limit),
		window:  window,
		buckets: make(map[string]*bucket),
	}
}

func (l *ipLimiter) allow(key string) bool {
	now := time.Now()
	l.mu.Lock()
	defer l.mu.Unlock()
	if len(l.buckets) > 4096 {
		for k, b := range l.buckets {
			if now.Sub(b.last) > 2*l.window {
				delete(l.buckets, k)
			}
		}
	}
	b, ok := l.buckets[key]
	if !ok {
		b = &bucket{tokens: l.limit, last: now}
		l.buckets[key] = b
	}
	elapsed := now.Sub(b.last).Seconds()
	b.tokens += elapsed * l.limit / l.window.Seconds()
	if b.tokens > l.limit {
		b.tokens = l.limit
	}
	b.last = now
	if b.tokens < 1 {
		return false
	}
	b.tokens--
	return true
}
