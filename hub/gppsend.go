package main

import (
	"errors"
	"log"
	"net/http"
	"os"
	"path/filepath"
	"strings"
)

// POST /api/gpp/send {"path": "..."}: the hub page's "Send to GPP" button on a file in
// the Beats folder. A copy goes into Get Producers Paid/, and from there to the app as a
// draft (the same as SEND TO GET PRODUCERS PAID on an MPC). The original stays put.
func (h *hub) gppSend(w http.ResponseWriter, r *http.Request) {
	var req struct {
		Path string `json:"path"`
	}
	if err := readJSON(r, &req); err != nil || req.Path == "" {
		httpErr(w, 400, errors.New("expected {\"path\": \"...\"}"))
		return
	}
	src, err := h.safePath(req.Path)
	if err != nil {
		httpErr(w, 400, err)
		return
	}
	if info, err := os.Lstat(src); err != nil || !info.Mode().IsRegular() {
		httpErr(w, 404, errors.New("file not found"))
		return
	}
	if !allowedExt[strings.ToLower(filepath.Ext(src))] {
		httpErr(w, 403, errors.New("that file type can't be sent"))
		return
	}
	gppRoot := filepath.Join(h.root, gppDirName)
	if rel, err := filepath.Rel(gppRoot, src); err == nil && !strings.HasPrefix(rel, "..") {
		httpErr(w, 400, errors.New("that file is already in Get Producers Paid"))
		return
	}
	if err := os.MkdirAll(gppRoot, 0o755); err != nil {
		httpErr(w, 500, err)
		return
	}
	dest := freeName(filepath.Join(gppRoot, filepath.Base(src)))
	if err := copyFile(src, dest); err != nil {
		httpErr(w, 500, err)
		return
	}
	if h.gpp != nil {
		h.gpp.Kick() // send it now
	}
	saved, _ := filepath.Rel(h.root, dest)
	log.Printf("hub page: %s -> %s", req.Path, saved)
	writeJSON(w, map[string]any{"saved": filepath.ToSlash(saved)})
}
