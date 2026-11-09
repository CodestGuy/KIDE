package main

import (
	"context"
	"errors"
	"log"
	"net/http"
	"os"
	"os/signal"
	"syscall"
	"time"

	"kide/server/internal/config"
	"kide/server/internal/httpapi"
	"kide/server/internal/store"
)

func main() {
	logger := log.New(os.Stdout, "", log.LstdFlags|log.LUTC)
	cfg, err := config.Load()
	if err != nil {
		logger.Printf("configuration error: %v", err)
		os.Exit(1)
	}

	startupCtx, cancelStartup := context.WithTimeout(context.Background(), 90*time.Second)
	defer cancelStartup()
	var db *store.Store
	for {
		db, err = store.Open(startupCtx, cfg.DatabaseURL)
		if err == nil {
			break
		}
		logger.Printf("waiting for PostgreSQL: %v", err)
		select {
		case <-startupCtx.Done():
			logger.Printf("database did not become ready: %v", startupCtx.Err())
			os.Exit(1)
		case <-time.After(2 * time.Second):
		}
	}
	defer db.Close()

	if err := db.Migrate(startupCtx); err != nil {
		logger.Printf("database migration failed: %v", err)
		os.Exit(1)
	}
	if err := db.DeleteExpiredSessions(context.Background()); err != nil {
		logger.Printf("expired session cleanup failed: %v", err)
	}

	api := httpapi.New(db, cfg.SessionTTL, cfg.MaxBodyBytes, logger)
	server := &http.Server{
		Addr:              cfg.ListenAddr,
		Handler:           api.Handler(),
		ReadHeaderTimeout: 5 * time.Second,
		ReadTimeout:       10 * time.Second,
		WriteTimeout:      15 * time.Second,
		IdleTimeout:       60 * time.Second,
		MaxHeaderBytes:    1 << 20,
	}

	ctx, stop := signal.NotifyContext(context.Background(), os.Interrupt, syscall.SIGTERM)
	defer stop()
	go func() {
		logger.Printf("KIDE account API listening on %s", cfg.ListenAddr)
		if err := server.ListenAndServe(); err != nil && !errors.Is(err, http.ErrServerClosed) {
			logger.Printf("HTTP server failed: %v", err)
			stop()
		}
	}()

	<-ctx.Done()
	shutdownCtx, cancelShutdown := context.WithTimeout(context.Background(), 10*time.Second)
	defer cancelShutdown()
	if err := server.Shutdown(shutdownCtx); err != nil {
		logger.Printf("HTTP shutdown failed: %v", err)
	}
	logger.Printf("KIDE account API stopped")
}
