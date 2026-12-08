package main

import (
	"net/http/httptest"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

// The hub page's Send to GPP: a copy lands in Get Producers Paid/, the original stays.
func TestGPPSendFromHubPage(t *testing.T) {
	root, _ := filepath.EvalSymlinks(t.TempDir())
	h := &hub{root: root, devices: map[string]time.Time{}, queue: map[string][]string{}, cue: map[string]string{}}
	os.MkdirAll(filepath.Join(root, "Albums"), 0o755)
	os.WriteFile(filepath.Join(root, "Albums", "Night Drive.wav"), []byte("beat"), 0o644)
	send := func(body string) *httptest.ResponseRecorder {
		rec := httptest.NewRecorder()
		h.gppSend(rec, httptest.NewRequest("POST", "/api/gpp/send", strings.NewReader(body)))
		return rec
	}
	if rec := send(`{"path":"Albums/Night Drive.wav"}`); rec.Code != 200 || !strings.Contains(rec.Body.String(), "Get Producers Paid/Night Drive.wav") {
		t.Fatalf("send: %d %s", rec.Code, rec.Body.String())
	}
	if b, _ := os.ReadFile(filepath.Join(root, "Get Producers Paid", "Night Drive.wav")); string(b) != "beat" {
		t.Fatal("copy missing")
	}
	if _, err := os.Stat(filepath.Join(root, "Albums", "Night Drive.wav")); err != nil {
		t.Fatal("original moved")
	}
	if rec := send(`{"path":"Albums/Night Drive.wav"}`); !strings.Contains(rec.Body.String(), "Night Drive (2).wav") {
		t.Fatalf("second send should not overwrite: %s", rec.Body.String())
	}
	for _, bad := range []string{`{"path":"../etc/passwd"}`, `{"path":"Get Producers Paid/Night Drive.wav"}`, `{"path":"nope.wav"}`, `{}`} {
		if rec := send(bad); rec.Code == 200 {
			t.Fatalf("%s should be refused", bad)
		}
	}
}
