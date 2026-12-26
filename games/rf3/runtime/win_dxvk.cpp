// msvcrt and the other Windows functions that DXVK (built with MinGW) imports.
#include "win.h"
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <mutex>
#include <sys/stat.h>
#include <unistd.h>

// A guest FILE is 48 bytes (msvcrt). Ours holds the host FILE* first; the three standard streams go to the log.
struct GFile { FILE* f; u8 pad[40]; };
static_assert(sizeof(GFile) == 48, "FILE");
static GFile g_std[3];
static thread_local int t_errno;
static bool isStd(const GFile* g) { return g >= g_std && g < g_std + 3; }
static void toLog(const char* s, size_t n) {
  static std::mutex m; static std::string line; std::lock_guard<std::mutex> l(m);
  for (size_t i = 0; i < n; i++) { if (s[i] == '\n' || line.size() > 1500) { if (!line.empty()) rlog("dxvk: %s", line.c_str()); line.clear(); } if (s[i] != '\n' && s[i] != '\r') line += s[i]; }
}
static u64 put(GFile* g, const void* p, size_t n) { if (isStd(g)) { toLog((const char*)p, n); return n; } size_t k = fwrite(p, 1, n, g->f); if (k != n) t_errno = errno; return k; }
static GFile* wrap(FILE* f) { if (!f) { t_errno = errno; return nullptr; } GFile* g = (GFile*)calloc(1, sizeof(GFile)); g->f = f; return g; }
static GFile* openAt(const std::u16string& name, const std::string& mode) {
  std::string h = host_path(name); if (h.empty()) { t_errno = ENOENT; return nullptr; }
  if (mode.find_first_of("wa+") != mode.npos && h.rfind(cfg.saveDir, 0) != 0) { t_errno = EACCES; return nullptr; }  // the game folder is read only for the guest
  std::string m; for (char c : mode) if (strchr("rwab+", c)) m += c; return wrap(fopen(h.c_str(), m.c_str()));
}
static int getC(GFile* g) { return isStd(g) ? -1 : fgetc(g->f); }
static void varargs(Ctx* c, int first, u64* v) { for (int i = 0; i < 24; i++) v[i] = getArg<u64>(c, first + i); }
static int print(GFile* g, const char* f, u64* va) { std::string s(8192, 0); int n = guest_format(&s[0], s.size(), f, va); put(g, s.data(), std::min<size_t>(n, s.size() - 1)); return n; }
static size_t timeText(char* o, size_t n, const char* f, const int* t) { struct tm m{}; memcpy(&m, t, 9 * sizeof(int)); return strftime(o, n, f, &m); }
static int wcmp(const wc* a, const wc* b, bool fold) { for (;; a++, b++) { wc x = fold ? wlower(*a) : *a, y = fold ? wlower(*b) : *b; if (x != y) return x < y ? -1 : 1; if (!x) return 0; } }
static void alias(const char* name, const char* of) { auto it = shims().find(of); if (it == shims().end()) fatal("no function %s to reuse", of); Shim s = it->second; shims()[name] = s; }

void reg_dxvk() {
  DEF("__iob_func", []() -> GFile* { return g_std; }); DEF("_errno", []() -> int* { return &t_errno; }); DEF("strerror", [](int e) -> const char* { return strerror(e); });
  DEF("fopen", [](const char* n, const char* m) { return openAt(to16(n), m); }); DEF("_wfopen", [](const wc* n, const wc* m) { return openAt(n, to8(m)); });
  DEF("_fdopen", [](int fd, const char* m) -> GFile* { if (fd >= 0 && fd < 3) return &g_std[fd]; return wrap(fdopen(fd, m)); });
  DEF("fclose", [](GFile* g) -> int { if (isStd(g)) return 0; int r = fclose(g->f); free(g); return r; });
  DEF("fflush", [](GFile* g) -> int { return !g || isStd(g) ? 0 : fflush(g->f); });
  DEF("_fileno", [](GFile* g) -> int { return isStd(g) ? (int)(g - g_std) : fileno(g->f); });
  DEF("fread", [](void* p, u64 s, u64 n, GFile* g) -> u64 { return isStd(g) ? 0 : fread(p, s, n, g->f); });
  DEF("fwrite", [](const void* p, u64 s, u64 n, GFile* g) -> u64 { if (!s) return 0; return put(g, p, s * n) / s; });
  DEF("fputs", [](const char* s, GFile* g) -> int { put(g, s, strlen(s)); return 0; });
  DEF("fputc", [](int c, GFile* g) -> int { char b = (char)c; put(g, &b, 1); return (u8)c; }); alias("putc", "fputc");
  DEF("putwc", [](u32 c, GFile* g) -> u32 { wc w = (wc)c; std::string s = to8(&w, 1); put(g, s.data(), s.size()); return w; });
  DEF("getc", getC); DEF("getwc", [](GFile* g) -> u32 { int c = getC(g); return c < 0 ? 0xFFFF : (u32)c; });
  DEF("ungetc", [](int c, GFile* g) -> int { return isStd(g) ? -1 : ungetc(c, g->f); });
  DEF("ungetwc", [](u32 c, GFile* g) -> u32 { return isStd(g) || c > 255 || ungetc((int)c, g->f) < 0 ? 0xFFFF : c; });
  DEF("fgetpos", [](GFile* g, i64* p) -> int { if (isStd(g)) return -1; *p = ftello(g->f); return *p < 0 ? -1 : 0; });
  DEF("fsetpos", [](GFile* g, const i64* p) -> int { return isStd(g) ? -1 : fseeko(g->f, *p, SEEK_SET); });
  DEF("ftell", [](GFile* g) -> int { return isStd(g) ? -1 : (int)ftello(g->f); });
  DEF("setvbuf", [](GFile*, char*, int, u64) -> int { return 0; });  // the guest buffer is left alone
  DEF("_read", [](int fd, void* p, u32 n) -> int { if (fd < 3) return 0; int r = (int)read(fd, p, n); if (r < 0) t_errno = errno; return r; });
  DEF("_write", [](int fd, const void* p, u32 n) -> int { if (fd < 3) { toLog((const char*)p, n); return (int)n; } int r = (int)write(fd, p, n); if (r < 0) t_errno = errno; return r; });
  DEF("_lseeki64", [](int fd, i64 o, int how) -> i64 { return fd < 3 ? -1 : (i64)lseek(fd, o, how); });
  DEF("_filelengthi64", [](int fd) -> i64 { struct stat s; return fstat(fd, &s) ? -1 : (i64)s.st_size; });
  DEF("_fstat64", [](int fd, u8* o) -> int { struct stat s; if (fstat(fd, &s)) { t_errno = errno; return -1; } memset(o, 0, 56); *(u16*)(o + 6) = (u16)s.st_mode; *(i64*)(o + 24) = s.st_size; *(i64*)(o + 32) = s.st_atime; *(i64*)(o + 40) = s.st_mtime; *(i64*)(o + 48) = s.st_ctime; return 0; });
  DEF("remove", [](const char* n) -> int { std::string h = host_path(to16(n)); return !h.empty() && h.rfind(cfg.saveDir, 0) == 0 && os_unlink(h.c_str()) ? 0 : -1; });

  shims()["printf"] = [](Ctx* c) { u64 v[24]; varargs(c, 1, v); c->gpr[0] = (u32)print(&g_std[1], (const char*)c->gpr[1], v); };
  shims()["fprintf"] = [](Ctx* c) { u64 v[24]; varargs(c, 2, v); c->gpr[0] = (u32)print((GFile*)c->gpr[1], (const char*)c->gpr[2], v); };
  shims()["sprintf"] = [](Ctx* c) { u64 v[24]; varargs(c, 2, v); c->gpr[0] = (u32)guest_format((char*)c->gpr[1], 1 << 30, (const char*)c->gpr[2], v); };
  DEF("vfprintf", [](GFile* g, const char* f, u64* va) -> int { return print(g, f, va); });

  DEF("getenv", [](const char* n) -> const char* { return getenv(n); });
  DEF("setlocale", [](int, const char*) -> const char* { return "C"; });
  DEF("localeconv", []() -> void* { static struct { const char* s[10]; char n[8]; const wc* w[8]; } l = {{".", "", "", "", "", "", "", "", "", ""}, {127, 127, 127, 127, 127, 127, 127, 127}, {u".", u"", u"", u"", u"", u"", u"", u""}}; return &l; });
  DEF("___lc_codepage_func", []() -> u32 { return 0; }); DEF("___mb_cur_max_func", []() -> int { return 1; });
  DEF("__setusermatherr", [](u64) {}); DEF("signal", [](int, u64) -> u64 { return 0; });
  static std::recursive_mutex crt[64]; DEF("_lock", [](u32 n) { crt[n & 63].lock(); }); DEF("_unlock", [](u32 n) { crt[n & 63].unlock(); });
  DEF("abort", []() { fatal("abort() called from guest %llx", (unsigned long long)rt_caller()); });
  DEF("_amsg_exit", [](int e) { fatal("C runtime error %d", e); });
  DEF("_assert", [](const char* m, const char* f, u32 line) { fatal("assert: %s (%s:%u)", m, f, line); });

  DEF("_aligned_malloc", [](u64 n, u64 a) -> void* { a = std::max<u64>(a, 16); void* r = w_alloc(n + a + 8); if (!r) return nullptr; u64 p = ((u64)r + 8 + a - 1) & ~(a - 1); ((void**)p)[-1] = r; return (void*)p; });
  DEF("_aligned_free", [](void** p) { if (p) w_free(p[-1]); });
  DEF("_strdup", [](const char* s) -> char* { if (!s) return nullptr; size_t n = strlen(s) + 1; char* p = (char*)w_alloc(n); if (p) memcpy(p, s, n); return p; });

  DEF("strlen", [](const char* s) -> u64 { return strlen(s); }); DEF("strcmp", [](const char* a, const char* b) -> int { return strcmp(a, b); }); DEF("strcoll", [](const char* a, const char* b) -> int { return strcmp(a, b); });
  DEF("strchr", [](const char* s, int c) -> const char* { return strchr(s, c); }); DEF("strstr", [](const char* a, const char* b) -> const char* { return strstr(a, b); });
  DEF("strxfrm", [](char* d, const char* s, u64 n) -> u64 { size_t l = strlen(s); if (l < n) memcpy(d, s, l + 1); return l; });
  DEF("strtoul", [](const char* s, char** e, int b) -> u32 { unsigned long long v = strtoull(s, e, b); if (v > 0xFFFFFFFFull && v < 0xFFFFFFFF00000000ull) { t_errno = ERANGE; return ~0u; } return (u32)v; });
  DEF("_ultoa", [](u32 v, char* o, int r) -> char* { char t[34]; int n = 0; if (r < 2 || r > 36) r = 10; do t[n++] = "0123456789abcdefghijklmnopqrstuvwxyz"[v % r]; while (v /= r); for (int i = 0; i < n; i++) o[i] = t[n - 1 - i]; o[n] = 0; return o; });
  DEF("memchr", [](const void* p, int c, u64 n) -> const void* { return memchr(p, c, n); }); DEF("memcmp", [](const void* a, const void* b, u64 n) -> int { return memcmp(a, b, n); });
  DEF("isspace", [](int c) -> int { return c == ' ' || (c >= 9 && c <= 13) ? 8 : 0; });
  DEF("iswctype", [](u32 c, u32 mask) -> int { return c == 0xFFFF ? 0 : ctype1((wc)c) & mask; });
  DEF("towlower", [](u32 c) -> u32 { return wlower((wc)c); }); DEF("towupper", [](u32 c) -> u32 { return wupper((wc)c); });
  DEF("wcslen", [](const wc* s) -> u64 { return wlen(s); });
  DEF("wcscmp", [](const wc* a, const wc* b) -> int { return wcmp(a, b, false); }); alias("wcscoll", "wcscmp"); DEF("_wcsicmp", [](const wc* a, const wc* b) -> int { return wcmp(a, b, true); });
  DEF("wcsxfrm", [](wc* d, const wc* s, u64 n) -> u64 { size_t l = wlen(s); if (l < n) memcpy(d, s, l * 2 + 2); return l; });
  DEF("strftime", [](char* o, u64 n, const char* f, const int* t) -> u64 { return timeText(o, n, f, t); });
  DEF("wcsftime", [](wc* o, u64 n, const wc* f, const int* t) -> u64 { char b[512]; if (!timeText(b, sizeof b, to8(f).c_str(), t)) return 0; std::u16string w = to16(b); if (w.size() >= n) return 0; memcpy(o, w.c_str(), w.size() * 2 + 2); return w.size(); });

  // Win32. Functions that differ only in name from one that exists are reused
  alias("_beginthreadex", "CreateThread"); alias("_endthreadex", "ExitThread"); alias("exit", "ExitProcess");
  { Shim s = shims()["CreateSemaphoreW"]; shims()["CreateSemaphoreA"] = [s](Ctx* c) { c->gpr[9] = 0; s(c); }; }  // an ANSI name is not taken over
  alias("GetWindowLongW", "GetWindowLongA"); alias("GetWindowLongPtrA", "GetWindowLongPtrW"); alias("SetWindowLongW", "SetWindowLongA");
  DEF("SetProcessAffinityMask", [](u64, u64) -> u32 { return 1; }); DEF("SetThreadContext", [](u64, u64) -> u32 { os_err(E_NOTSUP); return 0; });
  DEF("GetHandleInformation", [](u64 h, u32* f) -> u32 { Held o(h); if (!o && h < ~15ull) { os_err(E_BADH); return 0; } *f = 0; return 1; });
  DEF("DeviceIoControl", [](u64) -> u32 { os_err(E_NOTSUP); return 0; }); DEF("IsDBCSLeadByteEx", [](u32, u32) -> u32 { return 0; });
  DEF("GetTempPathA", [](u32 n, char* o) -> u32 { std::string h = host_path(u"S:\\temp"); if (!h.empty()) os_mkdir(h.c_str()); if (n <= 8) return 9; strcpy(o, "S:\\temp\\"); return 8; });
  DEF("GetTempFileNameA", [](const char* d, const char* pre, u32 u, char* o) -> u32 { u32 id = u ? u : (u32)(os_nanos() & 0xffff) | 1; snprintf(o, 260, "%s\\%.3s%x.tmp", d, pre ? pre : "", id); return id; });
  DEF("CreateCompatibleDC", [](u64) -> u64 { return 0x7001; });
  DEF("AllocateLocallyUniqueId", [](u64* p) -> u32 { static std::atomic<u64> k{1000}; *p = k++; return 1; });
  DEF("RegNotifyChangeKeyValue", [](u64, u32, u32, u64, u32) -> int { return 0; });
  { Shim w = shims()["RegOpenKeyExW"]; shims()["RegOpenKeyExA"] = [w](Ctx* c) { static thread_local std::u16string k; const char* s = (const char*)c->gpr[2]; k = to16(s ? s : ""); u64 old = c->gpr[2]; c->gpr[2] = (u64)k.c_str(); w(c); c->gpr[2] = old; }; }
}
