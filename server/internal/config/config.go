package config

import (
	"fmt"
	"os"
	"strconv"
	"time"
)

type Config struct {
	ListenAddr  string
	DatabaseURL string
	SessionTTL  time.Duration
	MaxBodyBytes int64
}

func Load() (Config, error) {
	cfg := Config{
		ListenAddr:  env("KIDE_LISTEN_ADDR", "0.0.0.0:8080"),
		DatabaseURL: os.Getenv("KIDE_DATABASE_URL"),
		SessionTTL:  30 * 24 * time.Hour,
		MaxBodyBytes: 1 << 20,
	}
	if cfg.DatabaseURL == "" {
		return Config{}, fmt.Errorf("KIDE_DATABASE_URL is required")
	}
	if value := os.Getenv("KIDE_SESSION_TTL"); value != "" {
		ttl, err := time.ParseDuration(value)
		if err != nil || ttl < time.Hour || ttl > 365*24*time.Hour {
			return Config{}, fmt.Errorf("KIDE_SESSION_TTL must be a duration between 1h and 8760h")
		}
		cfg.SessionTTL = ttl
	}
	if value := os.Getenv("KIDE_MAX_BODY_BYTES"); value != "" {
		parsed, err := strconv.ParseInt(value, 10, 64)
		if err != nil || parsed < 1024 || parsed > 8<<20 {
			return Config{}, fmt.Errorf("KIDE_MAX_BODY_BYTES must be between 1024 and 8388608")
		}
		cfg.MaxBodyBytes = parsed
	}
	return cfg, nil
}

func env(key, fallback string) string {
	if value := os.Getenv(key); value != "" {
		return value
	}
	return fallback
}
