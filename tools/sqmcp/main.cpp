// sqmcp - the direct line between the Claude desktop app and Squelchmoth on the same computer.
//
// The Claude desktop app starts this small program and talks to it over standard input / output (one JSON-RPC message
// per line). It passes every message to the Squelchmoth app's own control address on this machine
// (http://127.0.0.1:<port>/mcp/<secret>) and hands the answer back. Nothing leaves the computer: no public link, no
// account, no address that changes.
//
// When Squelchmoth is closed it answers by itself with one tool, open_squelchmoth, which starts the app; as soon as the
// app is up it tells Claude the tool list changed, and the whole set appears.
//
//   sqmcp --link-file <file holding the local address>      (what the app registers)
//   sqmcp <http://127.0.0.1:port/mcp/secret>                (fixed address, for testing)
//   sqmcp --app <path to the app> ...                       (which app open_squelchmoth starts; default: beside this file)
//
// Plain C++11 and sockets, no libraries.

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>

#ifdef _WIN32
 #define WIN32_LEAN_AND_MEAN
 #define NOMINMAX
 #include <winsock2.h>
 #include <ws2tcpip.h>
 #include <windows.h>
 #include <shellapi.h>
 #include <io.h>
 #include <fcntl.h>
 typedef SOCKET sock_t;
 #define SQ_BADSOCK INVALID_SOCKET
 static void closeSock (sock_t s) { closesocket (s); }
#else
 #include <arpa/inet.h>
 #include <netinet/in.h>
 #include <sys/socket.h>
 #include <sys/time.h>
 #include <sys/types.h>
 #include <unistd.h>
 #include <signal.h>
 typedef int sock_t;
 #define SQ_BADSOCK (-1)
 static void closeSock (sock_t s) { close (s); }
#endif

#ifndef SQMCP_VERSION
 #define SQMCP_VERSION "1.0"
#endif

static std::string linkFile, fixedUrl, appPath, selfPath;
static std::mutex outLock;
static std::atomic<bool> appUp { false }, quitting { false }, initialised { false };
static std::string sessionId;
static std::mutex sessionLock;

//======================================================================================================================
static void say (const std::string& line)
{
    std::lock_guard<std::mutex> g (outLock);
    fwrite (line.data(), 1, line.size(), stdout);
    fputc ('\n', stdout);
    fflush (stdout);
}

static std::string trim (std::string s)
{
    const char* ws = " \t\r\n";
    auto a = s.find_first_not_of (ws); if (a == std::string::npos) return {};
    auto b = s.find_last_not_of (ws);  return s.substr (a, b - a + 1);
}

struct Target { std::string host = "127.0.0.1"; int port = 0; std::string path; bool ok = false; };

/** The address is read again every time, so a new secret or a new port in the app is picked up without re-registering. */
static Target target()
{
    std::string url = fixedUrl;
    if (url.empty() && ! linkFile.empty())
    {
        std::ifstream in (linkFile.c_str(), std::ios::binary);
        std::string line; if (in && std::getline (in, line)) url = trim (line);
    }
    Target t;
    const std::string pre = "http://";
    if (url.compare (0, pre.size(), pre) != 0) return t;
    auto rest = url.substr (pre.size());
    auto slash = rest.find ('/');
    auto hostport = rest.substr (0, slash);
    t.path = slash == std::string::npos ? "/" : rest.substr (slash);
    auto colon = hostport.find (':');
    t.host = hostport.substr (0, colon);
    t.port = colon == std::string::npos ? 80 : atoi (hostport.substr (colon + 1).c_str());
    // this program only ever talks to this computer
    t.ok = t.port > 0 && (t.host == "127.0.0.1" || t.host == "localhost");
    if (t.host == "localhost") t.host = "127.0.0.1";
    return t;
}

struct Reply { bool reached = false; int status = 0; std::string body, session; };

static std::string lower (std::string s) { for (auto& c : s) c = (char) tolower ((unsigned char) c); return s; }

static std::string dechunk (const std::string& in)
{
    std::string out; size_t p = 0;
    while (p < in.size())
    {
        auto e = in.find ("\r\n", p); if (e == std::string::npos) break;
        auto n = (size_t) strtoul (in.substr (p, e - p).c_str(), nullptr, 16);
        if (n == 0) break;
        p = e + 2; if (p + n > in.size()) { out += in.substr (p); break; }
        out += in.substr (p, n); p += n + 2;
    }
    return out;
}

static Reply http (const Target& t, const char* method, const std::string& path, const std::string& body, int timeoutSeconds)
{
    Reply r;
    if (! t.ok) return r;
    sock_t s = socket (AF_INET, SOCK_STREAM, 0);
    if (s == SQ_BADSOCK) return r;

   #ifdef _WIN32
    DWORD tv = (DWORD) timeoutSeconds * 1000;
    setsockopt (s, SOL_SOCKET, SO_RCVTIMEO, (const char*) &tv, sizeof (tv));
    setsockopt (s, SOL_SOCKET, SO_SNDTIMEO, (const char*) &tv, sizeof (tv));
   #else
    timeval tv; tv.tv_sec = timeoutSeconds; tv.tv_usec = 0;
    setsockopt (s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof (tv));
    setsockopt (s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof (tv));
   #endif

    sockaddr_in a; memset (&a, 0, sizeof (a));
    a.sin_family = AF_INET; a.sin_port = htons ((unsigned short) t.port);
    inet_pton (AF_INET, t.host.c_str(), &a.sin_addr);
    if (connect (s, (sockaddr*) &a, sizeof (a)) != 0) { closeSock (s); return r; }

    std::string req = std::string (method) + " " + path + " HTTP/1.1\r\nHost: 127.0.0.1:" + std::to_string (t.port) + "\r\nConnection: close\r\n"
                      "Accept: application/json, text/event-stream\r\nUser-Agent: sqmcp/" SQMCP_VERSION "\r\n";
    { std::lock_guard<std::mutex> g (sessionLock); if (! sessionId.empty()) req += "Mcp-Session-Id: " + sessionId + "\r\n"; }
    if (strcmp (method, "POST") == 0) req += "Content-Type: application/json\r\nContent-Length: " + std::to_string (body.size()) + "\r\n";
    req += "\r\n" + body;

    size_t sent = 0;
    while (sent < req.size())
    {
        auto n = send (s, req.data() + sent, (int) std::min<size_t> (req.size() - sent, 1 << 20), 0);
        if (n <= 0) { closeSock (s); return r; }
        sent += (size_t) n;
    }

    std::string all; char buf[65536];
    for (;;) { auto n = recv (s, buf, sizeof (buf), 0); if (n <= 0) break; all.append (buf, (size_t) n); }
    closeSock (s);

    auto he = all.find ("\r\n\r\n");
    if (he == std::string::npos || all.compare (0, 5, "HTTP/") != 0) return r;
    r.reached = true;
    auto sp = all.find (' '); r.status = sp == std::string::npos ? 0 : atoi (all.c_str() + sp + 1);
    auto head = all.substr (0, he); r.body = all.substr (he + 4);
    auto lh = lower (head);
    if (lh.find ("transfer-encoding: chunked") != std::string::npos) r.body = dechunk (r.body);
    auto si = lh.find ("\r\nmcp-session-id:");
    if (si != std::string::npos)
    {
        auto v = head.substr (si + 17); v = trim (v.substr (0, v.find ("\r\n")));
        r.session = v;
    }
    return r;
}

static bool appIsUp()
{
    auto t = target();
    auto r = http (t, "GET", "/health", {}, 3);
    return r.reached && r.status == 200 && r.body.find ("squelchmoth") != std::string::npos;
}

//======================================================================================================================
// Just enough JSON reading to find a top-level member of one message: its raw text, strings and nesting respected.
static std::string member (const std::string& j, const std::string& key)
{
    size_t i = j.find ('{'); if (i == std::string::npos) return {};
    ++i; int depth = 0;
    while (i < j.size())
    {
        char c = j[i];
        if (c == '"')
        {
            size_t e = i + 1; while (e < j.size() && j[e] != '"') e += (j[e] == '\\') ? 2 : 1;
            std::string name = j.substr (i + 1, e - i - 1);
            size_t k = e + 1; while (k < j.size() && isspace ((unsigned char) j[k])) ++k;
            if (depth == 0 && k < j.size() && j[k] == ':')
            {
                ++k; while (k < j.size() && isspace ((unsigned char) j[k])) ++k;
                size_t v = k; int d = 0;
                while (v < j.size())
                {
                    char x = j[v];
                    if (x == '"') { ++v; while (v < j.size() && j[v] != '"') v += (j[v] == '\\') ? 2 : 1; }
                    else if (x == '{' || x == '[') ++d;
                    else if (x == '}' || x == ']') { if (d == 0) break; --d; }
                    else if (x == ',' && d == 0) break;
                    ++v;
                }
                auto raw = trim (j.substr (k, v - k));
                if (name == key) return raw;
                i = v; continue;
            }
            i = e + 1; continue;
        }
        if (c == '{' || c == '[') ++depth;
        else if (c == '}' || c == ']') { if (depth == 0) break; --depth; }
        ++i;
    }
    return {};
}

static std::string unquote (const std::string& raw)
{
    if (raw.size() >= 2 && raw.front() == '"' && raw.back() == '"') return raw.substr (1, raw.size() - 2);
    return raw;
}

static std::string result (const std::string& id, const std::string& resultJson)
{
    return "{\"jsonrpc\":\"2.0\",\"id\":" + id + ",\"result\":" + resultJson + "}";
}

static std::string text (const std::string& id, const std::string& words, bool isError)
{
    return result (id, "{\"content\":[{\"type\":\"text\",\"text\":\"" + words + "\"}],\"isError\":" + (isError ? "true" : "false") + "}");
}

//======================================================================================================================
static bool startApp()
{
    if (appPath.empty()) return false;
   #ifdef _WIN32
    std::wstring w (appPath.begin(), appPath.end());
    int n = MultiByteToWideChar (CP_UTF8, 0, appPath.c_str(), -1, nullptr, 0);
    if (n > 0) { w.assign ((size_t) n - 1, L'\0'); MultiByteToWideChar (CP_UTF8, 0, appPath.c_str(), -1, &w[0], n); }
    return (INT_PTR) ShellExecuteW (nullptr, L"open", w.c_str(), nullptr, nullptr, SW_SHOWNORMAL) > 32;
   #elif defined (__APPLE__)
    pid_t pid = fork();
    if (pid == 0) { fclose (stdin); fclose (stdout); execl ("/usr/bin/open", "open", "-a", appPath.c_str(), (char*) nullptr); _exit (127); }
    return pid > 0;
   #else
    pid_t pid = fork();
    if (pid == 0)
    {
        setsid(); fclose (stdin); fclose (stdout);
        if (freopen ("/dev/null", "r", stdin) == nullptr || freopen ("/dev/null", "w", stdout) == nullptr) {}
        execl (appPath.c_str(), appPath.c_str(), (char*) nullptr); _exit (127);
    }
    return pid > 0;
   #endif
}

static const char* closedWords =
    "Squelchmoth is not open on this computer. Call open_squelchmoth (or open the app by hand), then use its tools.";

static const char* openTool =
    "{\"name\":\"open_squelchmoth\",\"description\":\"Start the Squelchmoth app on this computer. Squelchmoth is closed right now, so this is the "
    "only tool; once the app is open its full set of tools (sessions, tracks, beats, mixing, mastering, video) appears by itself.\","
    "\"inputSchema\":{\"type\":\"object\",\"properties\":{}}}";

/** Answers a message without the app (it is closed). Empty = nothing to say (a notification). */
static std::string answerAlone (const std::string& msg)
{
    auto id = member (msg, "id");
    auto method = unquote (member (msg, "method"));
    if (id.empty()) return {};

    if (method == "initialize")
    {
        auto pv = unquote (member (member (msg, "params"), "protocolVersion"));
        if (pv.empty()) pv = "2025-06-18";
        return result (id, "{\"protocolVersion\":\"" + pv + "\",\"capabilities\":{\"tools\":{\"listChanged\":true}},"
                           "\"serverInfo\":{\"name\":\"Squelchmoth\",\"version\":\"" SQMCP_VERSION "\"},"
                           "\"instructions\":\"" + std::string (closedWords) + "\"}");
    }
    if (method == "ping")            return result (id, "{}");
    if (method == "tools/list")      return result (id, std::string ("{\"tools\":[") + openTool + "]}");
    if (method == "resources/list")  return result (id, "{\"resources\":[]}");
    if (method == "prompts/list")    return result (id, "{\"prompts\":[]}");
    if (method == "resources/templates/list") return result (id, "{\"resourceTemplates\":[]}");

    if (method == "tools/call")
    {
        auto name = unquote (member (member (msg, "params"), "name"));
        if (name != "open_squelchmoth") return text (id, closedWords, true);
        if (! appIsUp())
        {
            if (! startApp())
                return text (id, "Could not start Squelchmoth from here. Open it by hand; its tools appear as soon as it is running.", true);
            for (int i = 0; i < 90 && ! appIsUp(); ++i) std::this_thread::sleep_for (std::chrono::milliseconds (500));
        }
        if (! appIsUp())
            return text (id, "Squelchmoth was started but is not answering yet. Give it a few seconds, then try again.", true);
        appUp = true;
        say ("{\"jsonrpc\":\"2.0\",\"method\":\"notifications/tools/list_changed\"}");
        return text (id, "Squelchmoth is open. Its full set of tools is available now: start with get_session.", false);
    }
    return "{\"jsonrpc\":\"2.0\",\"id\":" + id + ",\"error\":{\"code\":-32601,\"message\":\"Squelchmoth is not open\"}}";
}

static std::string oneLine (std::string s)
{
    for (auto& c : s) if (c == '\n' || c == '\r') c = ' ';      // outside strings JSON line breaks are only spacing
    return trim (s);
}

static void handle (const std::string& msg)
{
    auto t = target();
    auto method = unquote (member (msg, "method"));
    auto r = http (t, "POST", t.path, msg, 1800);

    if (r.reached && r.status != 404)
    {
        if (! appUp.exchange (true) && initialised && method != "initialize")
            say ("{\"jsonrpc\":\"2.0\",\"method\":\"notifications/tools/list_changed\"}");
        if (! r.session.empty()) { std::lock_guard<std::mutex> g (sessionLock); sessionId = r.session; }
        if (method == "initialize") initialised = true;
        if (r.status == 202 || r.body.empty()) return;
        say (oneLine (r.body));
        return;
    }

    // closed (nothing listening), or something else owns that port / the secret is not the app's (404)
    if (appUp.exchange (false) && initialised && method != "initialize")
        say ("{\"jsonrpc\":\"2.0\",\"method\":\"notifications/tools/list_changed\"}");
    if (method == "initialize") initialised = true;
    auto a = answerAlone (msg);
    if (! a.empty()) say (a);
}

/** Tells Claude when the app opens or closes between its own messages, so the tool list follows the app. */
static void watch()
{
    while (! quitting)
    {
        for (int i = 0; i < 30 && ! quitting; ++i) std::this_thread::sleep_for (std::chrono::milliseconds (100));
        if (quitting || ! initialised) continue;
        bool up = appIsUp();
        if (up != appUp.exchange (up))
            say ("{\"jsonrpc\":\"2.0\",\"method\":\"notifications/tools/list_changed\"}");
    }
}

static std::string dirOf (const std::string& p)
{
    auto s = p.find_last_of ("/\\");
    return s == std::string::npos ? std::string (".") : p.substr (0, s);
}

static bool exists (const std::string& p) { std::ifstream f (p.c_str()); return (bool) f; }

int main (int argc, char** argv)
{
   #ifdef _WIN32
    WSADATA w; WSAStartup (MAKEWORD (2, 2), &w);
    _setmode (_fileno (stdout), _O_BINARY);
    _setmode (_fileno (stdin), _O_BINARY);
    { char p[MAX_PATH * 4] = {}; GetModuleFileNameA (nullptr, p, sizeof (p) - 1); selfPath = p; }
   #else
    signal (SIGPIPE, SIG_IGN);
    selfPath = argc > 0 ? argv[0] : "";
   #endif

    for (int i = 1; i < argc; ++i)
    {
        std::string a = argv[i];
        if (a == "--link-file" && i + 1 < argc) linkFile = argv[++i];
        else if (a == "--app" && i + 1 < argc)  appPath = argv[++i];
        else if (a == "--version")              { printf ("sqmcp %s\n", SQMCP_VERSION); return 0; }
        else if (a.compare (0, 7, "http://") == 0) fixedUrl = a;
    }

    if (appPath.empty())
    {
        auto d = dirOf (selfPath);
       #ifdef _WIN32
        if (exists (d + "\\Squelchmoth.exe")) appPath = d + "\\Squelchmoth.exe";
       #elif defined (__APPLE__)
        // <app>.app/Contents/Resources/sqmcp
        auto app = dirOf (dirOf (d));
        if (app.size() > 4 && app.compare (app.size() - 4, 4, ".app") == 0) appPath = app;
       #else
        if (exists (d + "/Squelchmoth")) appPath = d + "/Squelchmoth";
       #endif
    }

    appUp = appIsUp();
    std::thread watcher (watch);

    std::string line;
    while (std::getline (std::cin, line))
    {
        line = trim (line);
        if (line.empty()) continue;
        // The handshake and notifications go in order; every other request gets its own thread, so a long bounce
        // never holds up a ping or the next call.
        auto method = unquote (member (line, "method"));
        if (method == "initialize" || member (line, "id").empty()) handle (line);
        else std::thread ([line] { handle (line); }).detach();
    }

    quitting = true;
    watcher.join();
    return 0;
}
