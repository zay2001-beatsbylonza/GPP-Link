// GPP Link Desktop: talks to the GPP Link hub on this computer (http://127.0.0.1:47800).
// A tiny blocking HTTP client for Mac (BSD sockets) and Windows (Winsock). By BeatsbyLonza. MIT licence.
#pragma once

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#ifdef _WIN32
  #ifndef NOMINMAX
  #define NOMINMAX
  #endif
  #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
  #endif
  #include <winsock2.h>
  #include <ws2tcpip.h>
  #include <windows.h>
  typedef SOCKET hub_sock;
  static const hub_sock kBadSock = INVALID_SOCKET;
  static inline void hubClose(hub_sock s) { closesocket(s); }
#else
  #include <arpa/inet.h>
  #include <netinet/in.h>
  #include <netinet/tcp.h>
  #include <sys/socket.h>
  #include <sys/stat.h>
  #include <sys/time.h>
  #include <unistd.h>
  typedef int hub_sock;
  static const hub_sock kBadSock = -1;
  static inline void hubClose(hub_sock s) { close(s); }
#endif

namespace gpplink {

static const int kHubPort = 47800;

struct HubReply {
    int status = 0;           // HTTP status, 0 = couldn't reach the hub
    std::string body;
};

// Opens a file whose name is UTF-8 (Windows needs the wide-character call for names like "Beyoncé.wav").
static inline FILE* openUtf8(const char* path)
{
#ifdef _WIN32
    int n = MultiByteToWideChar(CP_UTF8, 0, path, -1, nullptr, 0);
    if (n <= 0) return nullptr;
    std::vector<wchar_t> w((size_t)n);
    MultiByteToWideChar(CP_UTF8, 0, path, -1, w.data(), n);
    return _wfopen(w.data(), L"rb");
#else
    return std::fopen(path, "rb");
#endif
}

static inline std::string baseName(const std::string& p)
{
    const size_t i = p.find_last_of("/\\");
    return i == std::string::npos ? p : p.substr(i + 1);
}

static inline std::string urlEncode(const std::string& s)
{
    static const char* hex = "0123456789ABCDEF";
    std::string o;
    for (unsigned char c : s)
    {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~')
            o += (char)c;
        else { o += '%'; o += hex[c >> 4]; o += hex[c & 15]; }
    }
    return o;
}

static inline void sockInit()
{
#ifdef _WIN32
    static bool done = false;
    if (!done) { WSADATA d; WSAStartup(MAKEWORD(2, 2), &d); done = true; }
#endif
}

static inline hub_sock hubConnect(int timeoutSec)
{
    sockInit();
    hub_sock s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == kBadSock) return kBadSock;
#ifdef _WIN32
    DWORD tv = (DWORD)timeoutSec * 1000;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char*)&tv, sizeof tv);
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (const char*)&tv, sizeof tv);
#else
    struct timeval tv; tv.tv_sec = timeoutSec; tv.tv_usec = 0;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
  #ifdef SO_NOSIGPIPE
    int one = 1; setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
  #endif
#endif
    sockaddr_in a; std::memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons((unsigned short)kHubPort);
    a.sin_addr.s_addr = htonl(0x7f000001);   // 127.0.0.1: the hub on this computer only
    if (connect(s, (sockaddr*)&a, sizeof a) != 0) { hubClose(s); return kBadSock; }
    return s;
}

static inline bool sendAll(hub_sock s, const char* p, size_t n)
{
    while (n > 0)
    {
#if defined(_WIN32)
        const int k = send(s, p, (int)(n > 65536 ? 65536 : n), 0);
#elif defined(MSG_NOSIGNAL)
        const ssize_t k = send(s, p, n, MSG_NOSIGNAL);
#else
        const ssize_t k = send(s, p, n, 0);
#endif
        if (k <= 0) return false;
        p += k; n -= (size_t)k;
    }
    return true;
}

// One request. body/bodyFile: what to send (at most one). progress (0..1) is updated while a file goes up.
static inline HubReply hubRequest(const char* method, const std::string& target, const std::string& body = "",
                                  const char* bodyFile = nullptr, const char* contentType = nullptr,
                                  int timeoutSec = 3, volatile float* progress = nullptr)
{
    HubReply rep;
    FILE* f = nullptr;
    long long len = (long long)body.size();
    if (bodyFile)
    {
        f = openUtf8(bodyFile);
        if (!f) { rep.status = -1; rep.body = "can't open that file"; return rep; }
#ifdef _WIN32
        _fseeki64(f, 0, SEEK_END); len = _ftelli64(f); _fseeki64(f, 0, SEEK_SET);
#else
        fseeko(f, 0, SEEK_END); len = (long long)ftello(f); fseeko(f, 0, SEEK_SET);
#endif
    }
    hub_sock s = hubConnect(timeoutSec);
    if (s == kBadSock) { if (f) std::fclose(f); return rep; }
    std::string head = std::string(method) + " " + target + " HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n"
                       "X-MPC-Device: GPP Link Desktop\r\nX-GPP-Desktop: 1\r\nUser-Agent: GPP-Link-Desktop/1.0\r\n";
    if (contentType) head += std::string("Content-Type: ") + contentType + "\r\n";
    if (bodyFile || !body.empty() || std::strcmp(method, "POST") == 0 || std::strcmp(method, "PUT") == 0)
        head += "Content-Length: " + std::to_string(len) + "\r\n";
    head += "\r\n";
    bool ok = sendAll(s, head.data(), head.size());
    if (ok && f)
    {
        std::vector<char> buf(256 * 1024);
        long long sent = 0;
        size_t n;
        while (ok && (n = std::fread(buf.data(), 1, buf.size(), f)) > 0)
        {
            ok = sendAll(s, buf.data(), n);
            sent += (long long)n;
            if (progress && len > 0) *progress = (float)((double)sent / (double)len);
        }
    }
    else if (ok && !body.empty())
        ok = sendAll(s, body.data(), body.size());
    if (f) std::fclose(f);
    if (!ok) { hubClose(s); rep.status = 0; return rep; }

    std::string in;
    char buf[8192];
    for (;;)
    {
        const int k = (int)recv(s, buf, sizeof buf, 0);
        if (k <= 0) break;
        in.append(buf, (size_t)k);
        if (in.size() > (8u << 20)) break;   // nothing the hub sends us is this big
    }
    hubClose(s);
    const size_t hdrEnd = in.find("\r\n\r\n");
    if (in.compare(0, 5, "HTTP/") != 0 || hdrEnd == std::string::npos) return rep;
    const size_t sp = in.find(' ');
    rep.status = std::atoi(in.c_str() + sp + 1);
    rep.body = in.substr(hdrEnd + 4);
    return rep;
}

// ---- just enough JSON for the hub's answers ----

// The string value of "key" (first match), "" if missing.
static inline std::string jsonString(const std::string& j, const char* key, size_t from = 0, size_t* at = nullptr)
{
    const std::string k = std::string("\"") + key + "\":";
    size_t p = j.find(k, from);
    if (p == std::string::npos) return "";
    p += k.size();
    while (p < j.size() && j[p] == ' ') ++p;
    if (p >= j.size() || j[p] != '"') return "";
    std::string out;
    for (++p; p < j.size() && j[p] != '"'; ++p)
    {
        if (j[p] == '\\' && p + 1 < j.size())
        {
            ++p;
            if (j[p] == 'u' && p + 4 < j.size())   // é etc.: keep as UTF-8
            {
                const unsigned cp = (unsigned)std::strtoul(j.substr(p + 1, 4).c_str(), nullptr, 16);
                p += 4;
                if (cp < 0x80) out += (char)cp;
                else if (cp < 0x800) { out += (char)(0xc0 | (cp >> 6)); out += (char)(0x80 | (cp & 0x3f)); }
                else { out += (char)(0xe0 | (cp >> 12)); out += (char)(0x80 | ((cp >> 6) & 0x3f)); out += (char)(0x80 | (cp & 0x3f)); }
                continue;
            }
            out += j[p] == 'n' ? '\n' : j[p];
        }
        else out += j[p];
    }
    if (at) *at = p;
    return out;
}

static inline bool jsonBool(const std::string& j, const char* key)
{
    const std::string k = std::string("\"") + key + "\":true";
    return j.find(k) != std::string::npos;
}

static inline std::string jsonEscape(const std::string& s)
{
    std::string o;
    for (char c : s)
    {
        if (c == '"' || c == '\\') { o += '\\'; o += c; }
        else if ((unsigned char)c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); o += b; }
        else o += c;
    }
    return o;
}

// MPCs with GPP Link open right now (from GET /api/devices), in name order.
static inline std::vector<std::string> onlineMPCs(const std::string& j)
{
    std::vector<std::string> out;
    size_t p = 0;
    for (;;)
    {
        const size_t obj = j.find('{', p);
        if (obj == std::string::npos) break;
        const size_t end = j.find('}', obj);
        if (end == std::string::npos) break;
        const std::string one = j.substr(obj, end - obj + 1);
        const std::string name = jsonString(one, "name");
        if (!name.empty() && one.find("\"online\":false") == std::string::npos) out.push_back(name);
        p = end + 1;
    }
    return out;
}

} // namespace gpplink
