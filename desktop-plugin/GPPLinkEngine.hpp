// GPP Link for MPC 3 (controller mode) and other DAWs: everything but the screen.
// By BeatsbyLonza. MIT licence.
//
// This is the MPC plugin's brain (plugin/src/MPCLink.cpp), moved to a computer:
// the same worker thread, the same lists, buttons and cassette, the same shared
// transfer core (plugin-core/mpclink.c). The hub sees it as one more MPC, named
// "MPC Controller", so the hub and phone pages can send beats to it.
//
// The MPC's drive is a folder in the Beats folder, next to From MPC and the others
// (the hub on this computer says where the Beats folder is):
//   Beats/MPC Controller/From Computer   what it receives (load them in MPC 3's browser)
//   Beats/MPC Controller/To Computer     export here in MPC 3 to send to the computer or GPP
// Its sends land where every MPC's do: Beats/From MPC/MPC Controller. If the hub runs on
// another computer, Documents/GPP Link stands in for it.
// PICK FILE adds any other file (a bounce somewhere else) to the top of the From MPC list.
//
// Threads: the worker does all network and disk work; the audio thread only reads
// a ready-decoded tape; the screen calls view(), setPick() and press(), which only
// copy or flag things.
#pragma once

#include "../plugin-core/mpclink.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#else
#  include <dirent.h>
#  include <sys/stat.h>
#  include <unistd.h>
#endif

namespace gpplink {

enum List { kListMac = 0, kListMpc, kListStems, kListRecv, kListCount };
enum Button { kBtnToMpc = 0, kBtnToFolder, kBtnToGpp, kBtnToStems, kBtnRecvFolder, kBtnRecvGpp, kBtnPlay, kBtnCount };

constexpr int kWaveBars = 32;
constexpr int kWaveLevels = 17;    // bar heights 0..16; +17 = the same height with a red (loud) tip
constexpr int kReelFrames = 12;
constexpr int kFftSize = 1024;
constexpr int kMaxFiles = 999;
constexpr size_t kMaxPreviewBytes = 128u << 20;
static const char* const kDeviceName = "MPC Controller";

// What the screen shows. view() fills it; the lists are only copied when they changed.
struct EngineView {
    std::string status;
    bool connected = false;
    std::vector<std::string> names[kListCount];   // what each picker lists
    int pick[kListCount] = {};
    bool lit[kBtnCount] = {};                      // working (send buttons) / playing (PLAY)
    int reel = 0;
    int bars[kWaveBars] = {};                      // frame in the bar strip (0..33)
    int listsVersion = -1;
    int version = -1;
    std::string inboxDir, outboxDir;
};

// ---- small helpers (UTF-8 paths, '/' separators: Windows accepts those too) ----

inline std::string baseName(const std::string& p)
{
    const size_t s = p.find_last_of("/\\");
    return s == std::string::npos ? p : p.substr(s + 1);
}

inline bool allowedExt(const std::string& name)
{
    static const char* const exts[] = {
        ".wav", ".aif", ".aiff", ".mp3", ".flac", ".ogg", ".m4a", ".mid", ".midi",
        ".xpj", ".xpm", ".xal", ".xpn", ".xmd", ".xfx", ".xpl", ".xpb" };
    const size_t dot = name.rfind('.');
    if (dot == std::string::npos) return false;
    std::string e = name.substr(dot);
    for (char& c : e) c = (char)std::tolower((unsigned char)c);
    for (const char* x : exts) if (e == x) return true;
    return false;
}

#ifdef _WIN32
inline std::wstring widen(const std::string& s)
{
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring w(n > 0 ? (size_t)n : 1, L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n);
    w.resize(w.size() - 1);
    return w;
}
inline std::string narrow(const wchar_t* w)
{
    const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    std::string s(n > 0 ? (size_t)n : 1, '\0');
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w, -1, &s[0], n, nullptr, nullptr);
    s.resize(s.size() - 1);
    return s;
}
#endif

inline bool isDir(const std::string& p)
{
#ifdef _WIN32
    const DWORD a = GetFileAttributesW(widen(p).c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
#else
    struct stat st;
    return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
#endif
}

inline bool isFile(const std::string& p)
{
#ifdef _WIN32
    const DWORD a = GetFileAttributesW(widen(p).c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
#else
    struct stat st;
    return stat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode);
#endif
}

inline bool makeDirs(const std::string& dir)
{
    for (size_t i = 1; i <= dir.size(); ++i)
    {
        if (i < dir.size() && dir[i] != '/' && dir[i] != '\\') continue;
        const std::string cur = dir.substr(0, i);
        if (cur.size() == 2 && cur[1] == ':') continue;   // "C:"
#ifdef _WIN32
        CreateDirectoryW(widen(cur).c_str(), nullptr);
#else
        mkdir(cur.c_str(), 0755);
#endif
    }
    return isDir(dir);
}

// Documents/GPP Link on this computer
inline std::string homeFolder()
{
#ifdef _WIN32
    const wchar_t* up = _wgetenv(L"USERPROFILE");
    std::string h = up ? narrow(up) : std::string("C:");
    for (char& c : h) if (c == '\\') c = '/';
    return h;
#else
    const char* h = std::getenv("HOME");
    return h && *h ? std::string(h) : std::string("/tmp");
#endif
}

struct LocalFile { std::string rel; long long mtime; };

// Every sendable file under root (skipping hidden names and the Sent folder), newest first.
inline void scanLocal(const std::string& root, const std::string& rel, std::vector<LocalFile>& out, int depth = 0)
{
    if (depth > 6 || (int)out.size() > 5000) return;
    const std::string dirPath = rel.empty() ? root : root + "/" + rel;
#ifdef _WIN32
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(widen(dirPath + "/*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        const std::string n = narrow(fd.cFileName);
        if (n.empty() || n[0] == '.' || (fd.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN)) continue;
        if (depth == 0 && n == "Sent") continue;
        const std::string childRel = rel.empty() ? n : rel + "/" + n;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) scanLocal(root, childRel, out, depth + 1);
        else if (allowedExt(n))
        {
            const long long t = (((long long)fd.ftLastWriteTime.dwHighDateTime << 32) | fd.ftLastWriteTime.dwLowDateTime) / 10000000LL;
            out.push_back({ childRel, t });
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
#else
    DIR* d = opendir(dirPath.c_str());
    if (!d) return;
    while (dirent* e = readdir(d))
    {
        const std::string n = e->d_name;
        if (n.empty() || n[0] == '.') continue;
        if (depth == 0 && n == "Sent") continue;
        const std::string childRel = rel.empty() ? n : rel + "/" + n;
        struct stat st;
        if (lstat((root + "/" + childRel).c_str(), &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) scanLocal(root, childRel, out, depth + 1);
        else if (S_ISREG(st.st_mode) && allowedExt(n)) out.push_back({ childRel, (long long)st.st_mtime });
    }
    closedir(d);
#endif
    if (depth == 0)
        std::sort(out.begin(), out.end(), [](const LocalFile& a, const LocalFile& b) { return a.mtime > b.mtime; });
}

inline std::string readFirstLine(const std::string& path)
{
#ifdef _WIN32
    FILE* f = _wfopen(widen(path).c_str(), L"r");
#else
    FILE* f = std::fopen(path.c_str(), "r");
#endif
    if (!f) return std::string();
    char buf[128] = {0};
    if (!std::fgets(buf, sizeof buf, f)) buf[0] = 0;
    std::fclose(f);
    std::string s = buf;
    while (!s.empty() && std::isspace((unsigned char)s.back())) s.pop_back();
    while (!s.empty() && std::isspace((unsigned char)s.front())) s.erase(0, 1);
    return s;
}

// A beat decoded for the cassette: interleaved 16-bit stereo at 44.1 kHz.
struct Tape { std::vector<int16_t> pcm; size_t frames = 0; };

class Engine
{
public:
    using Clock = std::chrono::steady_clock;

    Engine()
    {
        const std::string base = homeFolder() + "/Documents/GPP Link";
        hubFile_ = base + "/GPP Link hub.txt";
        fallbackDir_ = base;
        status_ = "Starting...";
        for (std::atomic<bool>& r : req_) r.store(false);
    }

    // The worker starts when the DAW first turns the plugin on (not while it only scans it).
    void start()
    {
        if (!started_.exchange(true)) worker_ = std::thread([this] { run(); });
    }

    ~Engine()
    {
        {
            std::lock_guard<std::mutex> lk(wakeMu_);
            stop_ = true;
        }
        ctx_.cancel = 1;   // a transfer in progress stops within one 16 KB chunk
        wake_.notify_all();
        if (worker_.joinable()) worker_.join();
        playing_ = false;
        delete active_.exchange(nullptr);   // the host has stopped calling process() by now
    }

    // ---------------- audio thread ----------------

    void setSampleRate(double sr)
    {
        if (sr < 1000.0) sr = 44100.0;
        step_.store((uint64_t)(44100.0 / sr * 65536.0 + 0.5));
    }

    // Audio passes straight through, plus the cassette preview while it plays.
    // Real-time safe: no locks, no allocation, no I/O.
    void process(const float** in, float** out, uint32_t frames)
    {
        for (int ch = 0; ch < 2; ++ch)
            if (out[ch] != in[ch]) std::memcpy(out[ch], in[ch], sizeof(float) * frames);
        const Tape* t = active_.load(std::memory_order_acquire);
        if (t && playing_.load(std::memory_order_relaxed))
        {
            uint64_t pos = pos_.load(std::memory_order_relaxed);   // 16.16 fixed point, in tape frames
            const uint64_t step = step_.load(std::memory_order_relaxed);
            const uint64_t end = (uint64_t)t->frames << 16;
            const float k = 0.8f / 32768.0f;
            for (uint32_t i = 0; i < frames; ++i)
            {
                if (pos >= end) { playing_.store(false); break; }
                const size_t f = (size_t)(pos >> 16);
                out[0][i] += t->pcm[2 * f] * k;
                out[1][i] += t->pcm[2 * f + 1] * k;
                pos += step;
            }
            pos_.store(pos, std::memory_order_relaxed);
        }
        blocks_.fetch_add(1, std::memory_order_release);
    }

    // ---------------- screen ----------------

    void view(EngineView& v)
    {
        std::lock_guard<std::mutex> lk(textMu_);
        v.status = status_;
        v.connected = connected_;
        for (int i = 0; i < kListCount; ++i) v.pick[i] = pick_[i];
        for (int i = 0; i < kBtnCount; ++i) v.lit[i] = lit_[i];
        v.reel = reel_;
        for (int b = 0; b < kWaveBars; ++b) v.bars[b] = bars_[b];
        v.version = version_;
        v.inboxDir = inboxDir_;
        v.outboxDir = outboxDir_;
        if (v.listsVersion != listsVersion_)
        {
            v.listsVersion = listsVersion_;
            v.names[kListMac].clear();
            for (const std::string& p : macFiles_) v.names[kListMac].push_back(baseName(p));
            v.names[kListMpc].clear();
            for (size_t i = 0; i < mpcFiles_.size(); ++i)
                v.names[kListMpc].push_back(baseName(mpcFiles_[i]) + (i == 0 && !pinned_.empty() && mpcFiles_[0] == pinned_ ? "  (picked)" : ""));
            v.names[kListStems].clear();
            for (const StemsFolder& f : stems_) v.names[kListStems].push_back(baseName(f.path) + " (" + std::to_string(f.files) + ")");
            v.names[kListRecv].clear();
            for (const std::string& p : recvFiles_) v.names[kListRecv].push_back(baseName(p));
        }
    }

    int version()
    {
        std::lock_guard<std::mutex> lk(textMu_);
        return version_;
    }

    // Turn a picker (the cassette follows the last of Computer Files / Received turned).
    void setPick(int list, int index)
    {
        std::lock_guard<std::mutex> lk(textMu_);
        const int n = (int)listSize(list);
        pick_[list] = std::max(0, std::min(index, std::max(0, n - 1)));
        if (list == kListMac) tapeSrc_.store(0);
        if (list == kListRecv) tapeSrc_.store(1);
        version_++;
    }

    void press(int b)
    {
        {
            std::lock_guard<std::mutex> lk(textMu_);
            if (b != kBtnPlay) { lit_[b] = true; version_++; }
        }
        req_[b].store(true);
        wake_.notify_all();
    }

    // PICK FILE: a file anywhere on this computer goes to the top of the From MPC list.
    void setPinned(const std::string& path)
    {
        {
            std::lock_guard<std::mutex> lk(textMu_);
            pinned_ = path;
        }
        rescanReq_.store(true);
        pinPick_.store(true);
        wake_.notify_all();
    }

private:
    // ---------------- worker thread ----------------

    void run()
    {
        mpclink_init(&ctx_, kDeviceName);
        ctx_.timeout_ms = 4000;

        Clock::time_point lastTry{}, lastList{}, lastInbox{}, lastCue{}, lastLocal = Clock::now();
        while (!sleepFor(playing_ ? 60 : 150))   // the visualizer moves ~16 times a second while playing
        {
            const Clock::time_point now = Clock::now();
            if (rescanReq_.exchange(false)) { rescanLocal(); lastLocal = now; }

            if (!connected_)
            {
                if (now - lastTry < std::chrono::seconds(5)) { dropRequests(); continue; }
                lastTry = now;
                connect();
                if (connected_) { refreshMacList(); refreshStems(); lastList = now; }
                continue;
            }

            showSource();   // before the buttons, so a send's message isn't covered up
            if (req_[kBtnToMpc].exchange(false))      { doGet();             release(kBtnToMpc); }
            if (req_[kBtnToFolder].exchange(false))   { doSend(false);       release(kBtnToFolder); }
            if (req_[kBtnToGpp].exchange(false))      { doSend(true);        release(kBtnToGpp); }
            if (req_[kBtnToStems].exchange(false))    { doSendStems();       release(kBtnToStems); }
            if (req_[kBtnRecvFolder].exchange(false)) { doSendRecv(false);   release(kBtnRecvFolder); }
            if (req_[kBtnRecvGpp].exchange(false))    { doSendRecv(true);    release(kBtnRecvGpp); }
            if (req_[kBtnPlay].exchange(false))       togglePlay();
            tickTape();

            if (now - lastCue > std::chrono::seconds(1))     // a beat cued on the phone page
            {
                lastCue = now;
                takeCue();
            }
            if (connected_ && !inboxDir_.empty() && now - lastInbox > std::chrono::seconds(3))   // files sent from the hub or phone page
            {
                lastInbox = now;
                const int n = mpclink_poll_inbox(&ctx_, inboxDir_.c_str());
                if (n > 0) { setActivity("Got " + std::to_string(n) + " from the computer"); rescanLocal(); }
                else if (n < 0) lost(n);
            }
            if (connected_ && now - lastList > std::chrono::seconds(10)) { refreshMacList(); refreshStems(); lastList = now; }
            if (now - lastLocal > std::chrono::seconds(10)) { rescanLocal(); lastLocal = now; }
        }
    }

    bool sleepFor(int ms)
    {
        std::unique_lock<std::mutex> lk(wakeMu_);
        wake_.wait_for(lk, std::chrono::milliseconds(ms), [this] { return stop_.load(); });
        return stop_.load();
    }

    // The hub on this computer first; then "GPP Link hub.txt" (an address like 192.168.1.20);
    // then a broadcast, for a hub on another computer.
    void connect()
    {
        setStatus("Looking for the hub...");
        mpclink_set_hub(&ctx_, "127.0.0.1", MPCLINK_PORT);
        std::snprintf(ctx_.hub_name, sizeof ctx_.hub_name, "%s", "this computer");
        int r = mpclink_ping(&ctx_);
        const std::string manual = readFirstLine(hubFile_);
        if (r != MPCLINK_OK && !manual.empty())
        {
            std::string host = manual;
            int port = MPCLINK_PORT;
            const size_t colon = manual.find(':');
            if (colon != std::string::npos) { host = manual.substr(0, colon); port = std::atoi(manual.c_str() + colon + 1); }
            mpclink_set_hub(&ctx_, host.c_str(), port);
            ctx_.hub_name[0] = 0;
            r = mpclink_ping(&ctx_);
        }
        if (r != MPCLINK_OK && manual.empty())
        {
            r = mpclink_discover(&ctx_, 1500);
            if (r == MPCLINK_OK) r = mpclink_ping(&ctx_);
        }
        if (r == MPCLINK_OK)
        {
            connected_ = true;
            setStatus(std::string("On ") + (ctx_.hub_name[0] ? ctx_.hub_name : ctx_.host));
            if (inboxDir_.empty()) pickDrive();
        }
        else
        {
            setStatus(manual.empty() ? "No hub found. Start GPP Link?" : "Can't reach " + manual);
        }
    }

    // The "MPC drive": Beats/MPC Controller when the hub is on this computer, else Documents/GPP Link.
    // Chosen once, the first time the hub answers.
    void pickDrive()
    {
        char root[1100] = {0};
        mpclink_hub_folder(&ctx_, root, sizeof root);
        std::string drive = root[0] ? std::string(root) + "/MPC Controller" : fallbackDir_;
        for (char& c : drive) if (c == '\\') c = '/';
        {
            std::lock_guard<std::mutex> lk(textMu_);
            inboxDir_ = drive + "/From Computer";
            outboxDir_ = drive + "/To Computer";
            version_++;
        }
        makeDirs(inboxDir_);
        makeDirs(outboxDir_);
        rescanLocal();
    }

    void lost(int err)
    {
        if (err == MPCLINK_ERR_NETWORK) { connected_ = false; setStatus("Lost the hub. Retrying..."); }
    }

    void takeCue()
    {
        char path[1024];
        const int r = mpclink_take_cue(&ctx_, path, sizeof path);
        if (r != MPCLINK_OK) { lost(r); return; }
        if (!path[0]) return;
        int idx = findMacFile(path);
        if (idx < 0) { refreshMacList(); idx = findMacFile(path); }
        if (idx < 0) { setActivity("Cued beat not found"); return; }
        if (playing_) stopTape("Stopped");
        tapeSrc_.store(0);
        setPickSelf(kListMac, idx);
        setActivity("Cued from phone: " + baseName(path));
    }

    int findMacFile(const std::string& path)
    {
        std::lock_guard<std::mutex> lk(textMu_);
        for (size_t i = 0; i < macFiles_.size() && (int)i <= kMaxFiles; ++i)
            if (macFiles_[i] == path) return (int)i;
        return -1;
    }

    void refreshStems()
    {
        std::vector<StemsFolder> found;
        const int r = mpclink_list_stems(&ctx_, [](const mpclink_entry* e, void* u) {
            auto* v = static_cast<std::vector<StemsFolder>*>(u);
            v->push_back({ e->path, (int)e->size });
            return (int)v->size() >= kMaxFiles + 1 ? 1 : 0;
        }, &found);
        if (r != MPCLINK_OK) { lost(r); return; }
        std::lock_guard<std::mutex> lk(textMu_);
        const bool changed = found.size() != stems_.size()
            || !std::equal(found.begin(), found.end(), stems_.begin(),
                           [](const StemsFolder& a, const StemsFolder& b) { return a.path == b.path && a.files == b.files; });
        if (!changed) return;
        stems_.swap(found);
        pick_[kListStems] = std::min(pick_[kListStems], std::max(0, (int)stems_.size() - 1));
        listsVersion_++; version_++;
    }

    void doSendStems()
    {
        std::string folder;
        {
            std::lock_guard<std::mutex> lk(textMu_);
            if (!stems_.empty()) folder = stems_[(size_t)std::min(pick_[kListStems], (int)stems_.size() - 1)].path;
        }
        if (folder.empty()) { setActivity("No stems folders"); return; }
        setActivity("Sending stems " + baseName(folder) + "...");
        int n = 0;
        const int r = mpclink_send_stems(&ctx_, folder.c_str(), &n);
        if (r == MPCLINK_OK) setActivity("Sent " + std::to_string(n) + " stems to GPP");
        else { setActivity(errText(r)); lost(r); }
    }

    static std::string errText(int r)
    {
        switch (r)
        {
            case MPCLINK_ERR_NETWORK: return "Can't reach the hub";
            case MPCLINK_ERR_HTTP: return "The hub refused it";
            case MPCLINK_ERR_IO: return "File error on this computer";
            default: return mpclink_strerror(r);
        }
    }

    // ---------------- cassette ----------------

    void tapePick(int& src, int& index, std::string& key, std::string& path)
    {
        src = tapeSrc_.load();
        std::lock_guard<std::mutex> lk(textMu_);
        index = pick_[src ? kListRecv : kListMac];
        const std::vector<std::string>& list = src ? recvFiles_ : macFiles_;
        if (list.empty()) { key.clear(); path.clear(); return; }
        const std::string& rel = list[(size_t)std::min(index, (int)list.size() - 1)];
        key = (src ? "recv:" : "mac:") + rel;
        path = src ? inboxDir_ + "/" + rel : rel;
    }

    void togglePlay()
    {
        int src, index;
        std::string key, path;
        tapePick(src, index, key, path);
        if (playing_)
        {
            if (key.empty() || key == tapePath_) { stopTape("Stopped"); return; }
            playing_ = false;
            shownPlaying_ = false;
            pos_.store(0);
        }
        if (key.empty())
        {
            setLit(kBtnPlay, false);
            setActivity(src ? "Nothing received yet" : connected_ ? "Pick a computer file first" : "Not connected yet");
            return;
        }
        if (key != tapePath_)
        {
            if (!connected_) { setLit(kBtnPlay, false); setActivity("Not connected yet"); return; }
            setActivity("Loading " + baseName(path) + "...");
            if (!loadTape(path, src == 1)) { setLit(kBtnPlay, false); return; }
            tapePath_ = key;
            tapeName_ = baseName(path);
        }
        tapeIndex_ = index;
        tapeSrcPlaying_ = src;
        playing_ = true;
        setLit(kBtnPlay, true);
        lastShownSec_ = -1;
    }

    void showSource()
    {
        const int src = tapeSrc_.load();
        if (src == shownSrc_) return;
        shownSrc_ = src;
        if (playing_) return;
        setActivity(src ? "Cassette: Received" : "Cassette: Computer Files");
    }

    bool loadTape(const std::string& path, bool local)
    {
        unsigned char* buf = nullptr;
        size_t len = 0;
        const int r = local ? mpclink_preview_file(&ctx_, path.c_str(), &buf, &len, kMaxPreviewBytes)
                            : mpclink_fetch_preview(&ctx_, path.c_str(), &buf, &len, kMaxPreviewBytes);
        if (r != MPCLINK_OK)
        {
            setActivity(r == MPCLINK_ERR_HTTP ? "Can't play this file" : errText(r));
            lost(r);
            return false;
        }
        if (len < 44 || std::memcmp(buf, "RIFF", 4) != 0 || std::memcmp(buf + 36, "data", 4) != 0)
        {
            std::free(buf);
            setActivity("Can't play this file");
            return false;
        }
        Tape* t = new Tape;
        t->frames = (len - 44) / 4;
        t->pcm.resize(t->frames * 2);
        for (size_t i = 0; i < t->frames * 2; ++i)
            t->pcm[i] = (int16_t)(buf[44 + 2 * i] | (buf[45 + 2 * i] << 8));
        std::free(buf);
        swapTape(t);
        tapePath_.clear();
        tapeFrames_ = t->frames;
        drawIdle();
        return true;
    }

    // The audio thread reads the pointer once per block: free the old tape after two more
    // blocks (or after ~300 ms if the DAW isn't running audio).
    void swapTape(Tape* t)
    {
        playing_ = false;
        pos_.store(0);
        const uint64_t seen = blocks_.load(std::memory_order_acquire);
        Tape* old = active_.exchange(t, std::memory_order_acq_rel);
        if (!old) return;
        for (int w = 0; w < 30 && blocks_.load(std::memory_order_acquire) < seen + 2; ++w)
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        delete old;
    }

    void stopTape(const char* why)
    {
        playing_ = false;
        shownPlaying_ = false;
        rewind();
        setLit(kBtnPlay, false);
        setActivity(why);
    }

    void rewind()
    {
        pos_.store(0);
        drawIdle();
    }

    void tickTape()
    {
        const bool was = shownPlaying_;
        shownPlaying_ = playing_;
        if (!playing_)
        {
            if (was)
            {
                rewind();
                setLit(kBtnPlay, false);
                setActivity("End of tape");
            }
            return;
        }
        {
            std::lock_guard<std::mutex> lk(textMu_);
            reel_ = (reel_ + 1) % kReelFrames;
            version_++;
        }
        const double frame = (double)(pos_.load() >> 16);
        drawLive((size_t)frame);
        const int sec = (int)(frame / 44100.0);
        if (sec != lastShownSec_)
        {
            lastShownSec_ = sec;
            const int total = (int)(tapeFrames_ / 44100);
            char t[32];
            std::snprintf(t, sizeof t, "  %d:%02d / %d:%02d", sec / 60, sec % 60, total / 60, total % 60);
            setActivity(tapeName_ + t);
        }
    }

    void drawIdle()
    {
        std::fill(level_, level_ + kWaveBars, 0.0f);
        std::lock_guard<std::mutex> lk(textMu_);
        for (int b = 0; b < kWaveBars; ++b) bars_[b] = 1;
        version_++;
    }

    void drawLive(size_t frame)
    {
        const Tape* t = active_.load(std::memory_order_acquire);
        if (!t || t->frames < (size_t)kFftSize) return;
        if (frame + kFftSize > t->frames) frame = t->frames - kFftSize;
        for (int i = 0; i < kFftSize; ++i)
        {
            const float w = 0.5f - 0.5f * std::cos(6.2831853f * i / (kFftSize - 1));
            fftRe_[i] = w * (t->pcm[2 * (frame + i)] + t->pcm[2 * (frame + i) + 1]) * (0.5f / 32768.0f);
            fftIm_[i] = 0.0f;
        }
        fft(fftRe_, fftIm_);
        int out[kWaveBars];
        for (int b = 0; b < kWaveBars; ++b)
        {
            const double f0 = 40.0 * std::pow(400.0, (double)b / kWaveBars);
            const double f1 = 40.0 * std::pow(400.0, (double)(b + 1) / kWaveBars);
            const int k0 = std::max(1, (int)(f0 / (44100.0 / kFftSize)));
            const int k1 = std::min(std::max(k0 + 1, (int)(f1 / (44100.0 / kFftSize)) + 1), kFftSize / 2);
            float e = 0.0f;
            for (int k = k0; k < k1; ++k) e = std::max(e, fftRe_[k] * fftRe_[k] + fftIm_[k] * fftIm_[k]);
            const float db = 10.0f * std::log10(e + 1e-12f) + 6.0f * (float)b / kWaveBars;
            const float target = std::min(1.0f, std::max(0.0f, (db + 18.0f) / 40.0f)) * 16.0f;
            level_[b] = target > level_[b] ? target : std::max(target, level_[b] - 2.2f);
            const int h = std::max(1, (int)std::lround(level_[b]));
            out[b] = h + (h >= 14 ? kWaveLevels : 0);
        }
        std::lock_guard<std::mutex> lk(textMu_);
        std::copy(out, out + kWaveBars, bars_);
        version_++;
    }

    static void fft(float* re, float* im)
    {
        const int n = kFftSize;
        for (int i = 1, j = 0; i < n; ++i)
        {
            int bit = n >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); }
        }
        for (int len = 2; len <= n; len <<= 1)
        {
            const float ang = -6.2831853f / len;
            const float wr = std::cos(ang), wi = std::sin(ang);
            for (int i = 0; i < n; i += len)
            {
                float cr = 1.0f, ci = 0.0f;
                for (int k = 0; k < len / 2; ++k)
                {
                    const int a = i + k, b = a + len / 2;
                    const float tr = re[b] * cr - im[b] * ci, ti = re[b] * ci + im[b] * cr;
                    re[b] = re[a] - tr; im[b] = im[a] - ti;
                    re[a] += tr; im[a] += ti;
                    const float nr = cr * wr - ci * wi;
                    ci = cr * wi + ci * wr; cr = nr;
                }
            }
        }
    }

    // ---------------- lists ----------------

    size_t listSize(int list) const   // textMu_ held
    {
        switch (list)
        {
            case kListMac: return macFiles_.size();
            case kListMpc: return mpcFiles_.size();
            case kListStems: return stems_.size();
            default: return recvFiles_.size();
        }
    }

    void refreshMacList()
    {
        std::vector<std::string> files;
        const int r = mpclink_list(&ctx_, [](const mpclink_entry* e, void* u) {
            auto* v = static_cast<std::vector<std::string>*>(u);
            v->push_back(e->path);
            return (int)v->size() >= kMaxFiles + 1 ? 1 : 0;
        }, &files);
        if (r != MPCLINK_OK) { lost(r); return; }
        std::lock_guard<std::mutex> lk(textMu_);
        if (files == macFiles_) return;
        const int keep = newIndexOf(pick_[kListMac], macFiles_, files);
        macFiles_.swap(files);
        if (keep >= 0)
        {
            pick_[kListMac] = keep;
            if (tapeSrcPlaying_ == 0 && tapeIndex_ >= 0) tapeIndex_ = keep;
        }
        pick_[kListMac] = std::min(pick_[kListMac], std::max(0, (int)macFiles_.size() - 1));
        listsVersion_++; version_++;
    }

    void rescanLocal()
    {
        std::string pinned;
        {
            std::lock_guard<std::mutex> lk(textMu_);
            pinned = pinned_;
        }
        std::vector<std::string> files, recv;
        if (!pinned.empty() && isFile(pinned)) files.push_back(pinned);
        if (!outboxDir_.empty())
            for (const std::string& rel : localList(outboxDir_)) files.push_back(outboxDir_ + "/" + rel);
        if (!inboxDir_.empty()) recv = localList(inboxDir_);
        std::lock_guard<std::mutex> lk(textMu_);
        const bool pickPinned = pinPick_.exchange(false) && !files.empty() && files[0] == pinned;
        if (files == mpcFiles_ && recv == recvFiles_)
        {
            if (pickPinned) { pick_[kListMpc] = 0; version_++; }
            return;
        }
        const int keepMpc = newIndexOf(pick_[kListMpc], mpcFiles_, files);
        const int keepRecv = newIndexOf(pick_[kListRecv], recvFiles_, recv);
        mpcFiles_.swap(files);
        recvFiles_.swap(recv);
        if (keepMpc >= 0) pick_[kListMpc] = keepMpc;
        if (keepRecv >= 0)
        {
            pick_[kListRecv] = keepRecv;
            if (tapeSrcPlaying_ == 1 && tapeIndex_ >= 0) tapeIndex_ = keepRecv;
        }
        if (pickPinned) pick_[kListMpc] = 0;   // PICK FILE: the new file is the pick
        pick_[kListMpc] = std::min(pick_[kListMpc], std::max(0, (int)mpcFiles_.size() - 1));
        pick_[kListRecv] = std::min(pick_[kListRecv], std::max(0, (int)recvFiles_.size() - 1));
        listsVersion_++; version_++;
    }

    // When a list changes (a new file arrives, newest first), keep the same file picked.
    static int newIndexOf(int cur, const std::vector<std::string>& before, const std::vector<std::string>& after)
    {
        if (before.empty() || before == after) return -1;
        const int i = std::min(cur, (int)before.size() - 1);
        const auto it = std::find(after.begin(), after.end(), before[(size_t)i]);
        if (it == after.end()) return -1;
        const int j = (int)(it - after.begin());
        return j == cur ? -1 : j;
    }

    static std::vector<std::string> localList(const std::string& dir)
    {
        std::vector<LocalFile> found;
        scanLocal(dir, "", found);
        std::vector<std::string> files;
        for (const LocalFile& f : found) { if ((int)files.size() > kMaxFiles) break; files.push_back(f.rel); }
        return files;
    }

    // SEND TO MPC: the Computer Files pick lands in From Computer.
    void doGet()
    {
        std::string path;
        {
            std::lock_guard<std::mutex> lk(textMu_);
            if (!macFiles_.empty()) path = macFiles_[(size_t)std::min(pick_[kListMac], (int)macFiles_.size() - 1)];
        }
        if (path.empty()) { setActivity("Nothing to get"); return; }
        setActivity("Getting " + baseName(path) + "...");
        char saved[1100] = {0};
        const int r = mpclink_download(&ctx_, path.c_str(), inboxDir_.c_str(), saved, sizeof saved);
        if (r == MPCLINK_OK) { setActivity("Got " + baseName(saved) + " (From Computer)"); rescanLocal(); }
        else { setActivity(errText(r)); lost(r); }
    }

    // SEND TO FOLDER / GPP with the From MPC pick. The file stays where it is.
    void doSend(bool toGpp)
    {
        std::string local, remote;
        {
            std::lock_guard<std::mutex> lk(textMu_);
            if (!mpcFiles_.empty())
            {
                local = mpcFiles_[(size_t)std::min(pick_[kListMpc], (int)mpcFiles_.size() - 1)];
                const std::string prefix = outboxDir_ + "/";
                remote = local.compare(0, prefix.size(), prefix) == 0 ? local.substr(prefix.size()) : baseName(local);
            }
        }
        if (local.empty()) { setActivity("Export to To Computer, or PICK FILE"); return; }
        setActivity("Sending " + baseName(local) + "...");
        const int r = mpclink_upload_to(&ctx_, local.c_str(), remote.c_str(), toGpp ? "gpp" : nullptr);
        if (r == MPCLINK_OK) setActivity(toGpp ? "Sent to GPP: " + baseName(local) : "Sent " + baseName(local));
        else { setActivity(errText(r)); lost(r); }
    }

    void doSendRecv(bool toGpp)
    {
        std::string rel;
        {
            std::lock_guard<std::mutex> lk(textMu_);
            if (!recvFiles_.empty()) rel = recvFiles_[(size_t)std::min(pick_[kListRecv], (int)recvFiles_.size() - 1)];
        }
        if (rel.empty()) { setActivity("Nothing received yet"); return; }
        setActivity("Sending " + baseName(rel) + "...");
        const std::string local = inboxDir_ + "/" + rel;
        const int r = mpclink_upload_to(&ctx_, local.c_str(), rel.c_str(), toGpp ? "gpp" : nullptr);
        if (r == MPCLINK_OK) setActivity(toGpp ? "Sent to GPP: " + baseName(rel) : "Sent " + baseName(rel));
        else { setActivity(errText(r)); lost(r); }
    }

    void dropRequests()
    {
        bool any = false;
        for (int b = 0; b < kBtnPlay; ++b)
            if (req_[b].exchange(false)) { any = true; release(b); }
        if (any) setActivity("Not connected yet");
        if (req_[kBtnPlay].exchange(false))
        {
            int src, index;   // without the hub, only the tape already loaded can play
            std::string key, path;
            tapePick(src, index, key, path);
            if (playing_ && (key.empty() || key == tapePath_)) stopTape("Stopped");
            else if (active_.load() && key == tapePath_) togglePlay();
            else { if (playing_) stopTape("Stopped"); setLit(kBtnPlay, false); setActivity("Not connected yet"); }
        }
        tickTape();
    }

    void release(int b) { setLit(b, false); }

    void setLit(int b, bool on)
    {
        std::lock_guard<std::mutex> lk(textMu_);
        lit_[b] = on;
        version_++;
    }

    void setPickSelf(int list, int i)
    {
        std::lock_guard<std::mutex> lk(textMu_);
        pick_[list] = i;
        version_++;
    }

    void setStatus(const std::string& s)
    {
        std::lock_guard<std::mutex> lk(textMu_);
        if (status_ == s) return;
        status_ = s;
        version_++;
    }
    void setActivity(const std::string& s)
    {
        std::lock_guard<std::mutex> lk(textMu_);
        status_ = s;
        version_++;
    }

    std::thread worker_;
    std::mutex wakeMu_;
    std::condition_variable wake_;
    std::atomic<bool> stop_{false};
    std::atomic<bool> req_[kBtnCount];
    std::atomic<bool> started_{false};
    std::atomic<bool> rescanReq_{false}, pinPick_{false};

    // cassette: the audio thread reads active_/pos_/playing_; the rest is the worker's
    std::atomic<Tape*> active_{nullptr};
    std::atomic<uint64_t> pos_{0}, step_{65536}, blocks_{0};
    std::atomic<bool> playing_{false};
    bool shownPlaying_ = false;
    std::string tapePath_, tapeName_;
    size_t tapeFrames_ = 0;
    int tapeIndex_ = -1, lastShownSec_ = -1;
    std::atomic<int> tapeSrc_{0};
    int tapeSrcPlaying_ = 0, shownSrc_ = 0;
    float level_[kWaveBars] = {};
    float fftRe_[kFftSize] = {}, fftIm_[kFftSize] = {};

    mpclink_ctx ctx_{};
    std::atomic<bool> connected_{false};
    std::string inboxDir_, outboxDir_, hubFile_, fallbackDir_;   // the dirs: set once by pickDrive (worker)

    std::mutex textMu_;   // guards everything below (read by the screen)
    std::string status_, pinned_;
    std::vector<std::string> macFiles_, mpcFiles_, recvFiles_;
    struct StemsFolder { std::string path; int files; };
    std::vector<StemsFolder> stems_;
    int pick_[kListCount] = {};
    bool lit_[kBtnCount] = {};
    int reel_ = 0;
    int bars_[kWaveBars] = { 1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1 };
    int listsVersion_ = 0, version_ = 0;
};

} // namespace gpplink
