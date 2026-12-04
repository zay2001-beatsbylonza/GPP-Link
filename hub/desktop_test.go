package main

import (
	"encoding/json"
	"net/http"
	"net/http/httptest"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

// The GPP Link desktop plugin sends files into From DAW/ and is never listed as an MPC.
func TestDesktopPluginUploads(t *testing.T) {
	root, _ := filepath.EvalSymlinks(t.TempDir())
	h := &hub{root: root, devices: map[string]time.Time{}, queue: map[string][]string{}, cue: map[string]string{}}
	put := func(path, dest string, desktop bool) *httptest.ResponseRecorder {
		q := "/api/upload?path=" + path
		if dest != "" {
			q += "&dest=" + dest
		}
		r := httptest.NewRequest("PUT", q, strings.NewReader("beat"))
		r.Header.Set("X-MPC-Device", "MPC 3 Desktop")
		if desktop {
			r.Header.Set("X-GPP-Desktop", "1")
		}
		rec := httptest.NewRecorder()
		h.upload(rec, r)
		return rec
	}
	if rec := put("Night%20Drive.wav", "daw", true); rec.Code != http.StatusOK || !strings.Contains(rec.Body.String(), `"saved":"From DAW/Night Drive.wav"`) {
		t.Fatalf("desktop upload: %d %s", rec.Code, rec.Body.String())
	}
	if b, _ := os.ReadFile(filepath.Join(root, "From DAW", "Night Drive.wav")); string(b) != "beat" {
		t.Fatalf("saved: %q", b)
	}
	if rec := put("Night%20Drive.wav", "gpp", true); rec.Code != http.StatusOK || !strings.Contains(rec.Body.String(), "Get Producers Paid/") {
		t.Fatalf("desktop to gpp: %d %s", rec.Code, rec.Body.String())
	}
	// not listed as an MPC (the phone page and the plugin's MPC picker list only MPCs)
	rec := httptest.NewRecorder()
	h.listDevices(rec, httptest.NewRequest("GET", "/api/devices", nil))
	var got []map[string]any
	json.Unmarshal(rec.Body.Bytes(), &got)
	if len(got) != 0 {
		t.Fatalf("desktop plugin listed as a device: %s", rec.Body.String())
	}
	// but the hub page shows it as connected
	rec = httptest.NewRecorder()
	h.hello(rec, httptest.NewRequest("GET", "/api/hello", nil))
	if !strings.Contains(rec.Body.String(), `"desktop":true`) {
		t.Fatalf("desktop plugin not shown as connected: %s", rec.Body.String())
	}
	// an MPC still is
	put("x.wav", "", false)
	rec = httptest.NewRecorder()
	h.listDevices(rec, httptest.NewRequest("GET", "/api/devices", nil))
	if !strings.Contains(rec.Body.String(), "MPC 3 Desktop") {
		t.Fatalf("MPC not listed: %s", rec.Body.String())
	}
}
