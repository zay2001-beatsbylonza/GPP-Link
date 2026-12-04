package main

import (
	"net/http/httptest"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

// GPP Link for MPC 3 controller mode keeps its folders in "Beats/MPC Controller":
// the hub tells this computer (only) where the Beats folder is, and doesn't list that folder.
func TestControllerFolder(t *testing.T) {
	root, _ := filepath.EvalSymlinks(t.TempDir())
	h := &hub{root: root, devices: map[string]time.Time{}, queue: map[string][]string{}, cue: map[string]string{}}
	for _, f := range []string{"beat.wav", "MPC Controller/From Computer/beat.wav", "MPC Controller/To Computer/export.wav",
		"MPC Controller/To Computer/Song Stems/a.wav", "MPC Controller/To Computer/Song Stems/b.wav"} {
		os.MkdirAll(filepath.Dir(filepath.Join(root, f)), 0o755)
		os.WriteFile(filepath.Join(root, f), []byte("x"), 0o644)
	}

	r := httptest.NewRequest("GET", "/api/hello", nil)
	r.RemoteAddr = "127.0.0.1:5000"
	rec := httptest.NewRecorder()
	h.hello(rec, r)
	if !strings.Contains(rec.Body.String(), `"root":`) {
		t.Fatalf("this computer should get the Beats folder: %s", rec.Body.String())
	}
	r.RemoteAddr = "192.168.1.30:5000"
	rec = httptest.NewRecorder()
	h.hello(rec, r)
	if strings.Contains(rec.Body.String(), `"root":`) {
		t.Fatalf("another computer got the Beats folder path: %s", rec.Body.String())
	}

	rec = httptest.NewRecorder()
	h.list(rec, httptest.NewRequest("GET", "/api/list?format=tsv", nil))
	if got := rec.Body.String(); strings.Contains(got, "MPC Controller") || !strings.Contains(got, "beat.wav") {
		t.Fatalf("list should skip MPC Controller: %q", got)
	}
	for _, s := range h.stemFolders() {
		if strings.Contains(s.Path, "MPC Controller") {
			t.Fatalf("stems should skip MPC Controller: %v", s.Path)
		}
	}
}
