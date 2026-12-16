/* LD_PRELOAD (x86-64) fix for Spotify under FEX-Emu. Built without libc headers.
 * 1. Fix: start Spotify child processes with /usr/bin/FEX directly. Going through binfmt_misc
 *    (binfmt-dispatcher), they never start, and Spotify then crashes on purpose.
 * 2. Diagnostics: if CRASHLOG_DIR is set, record fatal signals and process launches there. */
typedef unsigned long u64;
extern void *dlsym(void *, const char *);
extern int snprintf(char *, u64, const char *, ...);
extern int open(const char *, int, ...);
extern long read(int, void *, u64), write(int, const void *, u64), syscall(long, ...);
extern int close(int), getpid(void);
extern char *getenv(const char *);
struct ksa { void (*h)(int, void *, void *); u64 mask[16]; int flags; void (*restorer)(void); };
static int (*real_sigaction)(int, const struct ksa *, struct ksa *);
static struct ksa app[65];
static int logfd = -1, count;
static int logging;
static int watched(int s) { return logging && s == 4 || s == 5 || s == 6 || s == 7 || s == 11; }
#define LOG(...) do { if (logfd < 0) break; char b_[512]; int n_ = snprintf(b_, sizeof b_, __VA_ARGS__); write(logfd, b_, n_ > 511 ? 511 : n_); } while (0)
static void dump_maps(void) { char b[4096]; long n; int f = open("/proc/self/maps", 0); while ((n = read(f, b, sizeof b)) > 0) write(logfd, b, n); close(f); }
static int readable(u64 a) { static int q[2] = {-1,-1}; if (q[0] < 0 && syscall(22 /*pipe*/, q)) return 0; char t[8]; if (syscall(1, q[1], (void *)a, 8) != 8) return 0; read(q[0], t, 8); return 1; }
static void handler(int sig, void *info, void *uc) {
  u64 *g = (u64 *)((char *)uc + 40);
  if (count++ < 40) {
    int code = ((int *)info)[2];
    LOG("\n=== SIGNAL %d code=%d tid=%ld addr=%lx rip=%lx rsp=%lx rbp=%lx err=%lx trapno=%lu\n", sig, code, syscall(186), ((u64 *)info)[2], g[16], g[15], g[10], g[19], g[20]);
    LOG("rax=%lx rbx=%lx rcx=%lx rdx=%lx rsi=%lx rdi=%lx r8=%lx r9=%lx r10=%lx r11=%lx r12=%lx r13=%lx r14=%lx r15=%lx\n", g[13], g[11], g[14], g[12], g[9], g[8], g[0], g[1], g[2], g[3], g[4], g[5], g[6], g[7]);
    if (readable(g[16] - 32)) { LOG("code[-32..16]="); for (int i = -32; i < 16; i++) LOG("%02x", ((unsigned char *)g[16])[i]); LOG("\n"); }
    char name[32] = {0}; syscall(157 /*prctl*/, 16 /*PR_GET_NAME*/, name); LOG("thread=%s\n", name);
    u64 bp = g[10];
    for (int i = 0; i < 16 && bp && !(bp & 7) && readable(bp) && readable(bp + 8); i++) { LOG("frame %d %lx\n", i, ((u64 *)bp)[1]); u64 n = ((u64 *)bp)[0]; if (n <= bp) break; bp = n; }
    for (u64 a = g[15] & ~7UL; a < g[15] + 2048 && readable(a); a += 8) if (*(u64 *)a > 0x10000000000UL) LOG("s %lx %lx\n", a - g[15], *(u64 *)a);
    LOG("--- maps\n"); dump_maps(); LOG("--- end\n");
  }
  struct ksa *h = &app[sig];
  if ((u64)h->h > 1) { if (h->flags & 4 /*SA_SIGINFO*/) h->h(sig, info, uc); else ((void (*)(int))h->h)(sig); return; }
  struct ksa d = {0}; real_sigaction(sig, &d, 0); syscall(200 /*tkill*/, syscall(186), sig);
}
static void init(void) {
  if (real_sigaction) return;
  if (!getenv("CRASHLOG_DIR")) { real_sigaction = dlsym((void *)-1L, "sigaction"); return; }
  real_sigaction = dlsym((void *)-1L, "sigaction");
  const char *dir = getenv("CRASHLOG_DIR"); char p[512]; snprintf(p, sizeof p, "%s/crash.%d", dir ? dir : "/tmp", getpid());
  logfd = open(p, 01 | 0100 | 02000 | 02000000, 0600);
  char c[1024]; int f = open("/proc/self/cmdline", 0); long n = read(f, c, sizeof c - 1); close(f);
  for (long i = 0; i < n; i++) if (!c[i]) c[i] = ' ';
  if (n > 0) { LOG("cmd: "); write(logfd, c, n); LOG("\n"); }
}
extern void _Exit(int) __attribute__((noreturn));
void _exit(int code) { LOG("_exit(%d) pid=%d from %lx\n", code, getpid(), (u64)__builtin_return_address(0)); syscall(231, code); for (;;); }
__attribute__((constructor)) static void setup(void) {
  logging = getenv("CRASHLOG_DIR") != 0;
  init();
  if (!logging) return;
  int sigs[] = {4, 5, 6, 7, 11};
  for (int i = 0; i < 5; i++) { struct ksa s = {0}; s.h = handler; s.flags = 4 | 0x08000000 /*SA_ONSTACK*/ | 0x40000000 /*SA_NODEFER*/; real_sigaction(sigs[i], &s, &app[sigs[i]]); }
}
int sigaction(int sig, const struct ksa *act, struct ksa *old) {
  init();
  if (!watched(sig)) return real_sigaction(sig, act, old);
  if (old) *old = app[sig];
  if (act) app[sig] = *act;
  return 0;
}

static void logexec(const char *what, const char *path, char *const argv[]) {
  const char *dir = getenv("CRASHLOG_DIR"); if (!dir) return; char f[512], b[2048]; snprintf(f, sizeof f, "%s/exec.log", dir);
  int fd = open(f, 01 | 0100 | 02000 | 02000000, 0600); int n = snprintf(b, sizeof b, "%d %s %s ::", getpid(), what, path);
  for (int i = 0; argv && argv[i] && n < 1900; i++) n += snprintf(b + n, sizeof b - n, " %.200s", argv[i]);
  if (n > 2046) n = 2046; b[n++] = '\n'; write(fd, b, n); close(fd);
}
extern int *__errno_location(void);
extern int strcmp(const char *, const char *);
extern long readlink(const char *, char *, u64);
static char self[4096];
static void findself(void) { if (!self[0]) { long n = readlink("/proc/self/exe", self, sizeof self - 1); if (n > 0) self[n] = 0; } }
static int isself(const char *p) { findself(); return !strcmp(p, "/proc/self/exe") || !strcmp(p, self); }
/* Start copies of ourselves with FEX directly, not through binfmt_misc. */
static int viafex(char *const a[], char **out) {
  if (!self[0]) { long n = readlink("/proc/self/exe", self, sizeof self - 1); if (n <= 0) return 0; self[n] = 0; }
  int i = 1, j = 0; out[j++] = "/usr/bin/FEX"; out[j++] = self;
  while (a[i] && j < 250) out[j++] = a[i++];
  out[j] = 0; logexec("via-fex", self, 0); return 1;
}
int execve(const char *p, char *const a[], char *const e[]) { char *v[256]; logexec("execve", p, a); if (isself(p) && viafex(a, v)) syscall(59, v[0], v, e); else syscall(59, p, a, e); logexec("execve-failed", p, 0); return -1; }
int execvp(const char *p, char *const a[]) { char *v[256]; int (*f)(const char *, char *const *) = dlsym((void *)-1L, "execvp"); logexec("execvp", p, a); if (isself(p) && viafex(a, v)) f(v[0], v); else f(p, a); char m[32]; snprintf(m, 32, "errno=%d", *__errno_location()); logexec(m, p, 0); return -1; }
extern char **environ;
int execv(const char *p, char *const a[]) { return execve(p, a, environ); }
