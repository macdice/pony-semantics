/* Stand-ins for the parts of ponyc that need LLVM, so that its front end
   (the lexer, parser and every pass up to verify) builds without it.

   - Code generation: never reached when ponyc is run with --pass=verify
     or earlier; it aborts if it is.  Setting up and tearing down do
     nothing, but for the target triple, which the passes need (ifdef
     linux and the like): the host's, unless --triple gives one.
   - The target_is_* tests (codegen/genopt.cc), which ask LLVM's Triple:
     here they read the triple's architecture and OS fields themselves.
   - Pass timing (pass/timing.cc), which uses LLVM's timers: always off. */

#include "libponyc/pass/pass.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void unreachable(const char* what)
{
  fprintf(stderr, "ponyc-front: %s needs code generation, which this build leaves out\n", what);
  abort();
}

/* The host's triple, as LLVM's default target triple names it. */
static char* host_triple(void)
{
#if defined(__x86_64__)
  const char* arch = "x86_64";
#elif defined(__aarch64__)
  const char* arch = "aarch64";
#elif defined(__i386__)
  const char* arch = "i386";
#elif defined(__riscv) && __riscv_xlen == 64
  const char* arch = "riscv64";
#else
  const char* arch = "unknown";
#endif
#if defined(__linux__)
  const char* rest = "-unknown-linux-gnu";
#elif defined(__APPLE__)
  const char* rest = "-apple-macosx";
#elif defined(__FreeBSD__)
  const char* rest = "-unknown-freebsd";
#else
  const char* rest = "-unknown-unknown";
#endif
  char* t = malloc(strlen(arch) + strlen(rest) + 1);
  strcpy(t, arch);
  strcat(t, rest);
  return t;
}

bool codegen_llvm_init(void) { return true; }
void codegen_llvm_shutdown(void) {}

bool codegen_pass_init(pass_opt_t* opt)
{
  if(opt->triple == NULL)
    opt->triple = host_triple();
  return true;
}

void codegen_pass_cleanup(pass_opt_t* opt) { (void)opt; }

bool codegen(ast_t* program, pass_opt_t* opt)
{ (void)program; (void)opt; unreachable("codegen"); return false; }
bool genexport_header(ast_t* program, pass_opt_t* opt)
{ (void)program; (void)opt; unreachable("genexport_header"); return false; }
bool gencshim(ast_t* program, pass_opt_t* opt)
{ (void)program; (void)opt; unreachable("gencshim"); return false; }

/* The triple's fields: ARCH-VENDOR-OS[-ENV]. */

static void arch_of(const char* t, char* out, size_t n)
{
  size_t i = 0;
  while(t[i] && t[i] != '-' && i + 1 < n) { out[i] = t[i]; i++; }
  out[i] = 0;
}

static bool os_is(const char* t, const char* os)
{
  /* OS is the third field; match its start (linux, freebsd13, macosx14). */
  const char* p = strchr(t, '-');
  if(p == NULL) return false;
  p = strchr(p + 1, '-');
  if(p == NULL) return false;
  return strncmp(p + 1, os, strlen(os)) == 0;
}

static bool arch_is(const char* t, const char* prefix)
{
  char a[32];
  arch_of(t, a, sizeof a);
  return strncmp(a, prefix, strlen(prefix)) == 0;
}

static bool arch_64(const char* t)
{
  return arch_is(t, "x86_64") || arch_is(t, "aarch64") || arch_is(t, "arm64")
    || arch_is(t, "riscv64") || arch_is(t, "ppc64") || arch_is(t, "powerpc64")
    || arch_is(t, "s390x") || arch_is(t, "sparcv9") || arch_is(t, "mips64");
}

bool target_is_linux(char* t) { return os_is(t, "linux"); }
bool target_is_freebsd(char* t) { return os_is(t, "freebsd"); }
bool target_is_dragonfly(char* t) { return os_is(t, "dragonfly"); }
bool target_is_openbsd(char* t) { return os_is(t, "openbsd"); }
bool target_is_bsd(char* t)
{ return target_is_dragonfly(t) || target_is_freebsd(t) || target_is_openbsd(t); }
bool target_is_macosx(char* t)
{ return os_is(t, "macosx") || os_is(t, "darwin") || os_is(t, "macos"); }
bool target_is_windows(char* t) { return os_is(t, "windows") || os_is(t, "win32"); }
bool target_is_posix(char* t)
{
  return target_is_macosx(t) || target_is_freebsd(t) || target_is_linux(t)
    || target_is_dragonfly(t) || target_is_openbsd(t);
}

bool target_is_x86(char* t)
{
  /* LLVM's arch type prefix "x86": x86_64 and i386 to i686. */
  return arch_is(t, "x86_64") || arch_is(t, "i386") || arch_is(t, "i486")
    || arch_is(t, "i586") || arch_is(t, "i686") || arch_is(t, "x86");
}

bool target_is_arm(char* t)
{ return arch_is(t, "arm") || arch_is(t, "aarch64") || arch_is(t, "thumb"); }
bool target_is_ilp32(char* t) { return !arch_64(t); }
bool target_is_arm32(char* t) { return arch_is(t, "arm") && !arch_is(t, "arm64") && target_is_ilp32(t); }
bool target_is_riscv(char* t) { return arch_is(t, "riscv32") || arch_is(t, "riscv64"); }
bool target_is_ppc(char* t) { return arch_is(t, "ppc") || arch_is(t, "powerpc"); }
bool target_is_lp64(char* t) { return arch_64(t) && !target_is_windows(t); }
bool target_is_llp64(char* t) { return arch_64(t) && target_is_windows(t); }
bool target_is_native128(char* t)
{
  /* Not 32-bit and not MSVC. */
  return arch_64(t) && !(target_is_windows(t) && strstr(t, "msvc") != NULL);
}
bool target_is_bigendian(char* t)
{
  return arch_is(t, "ppc") || arch_is(t, "powerpc") || arch_is(t, "s390x")
    || arch_is(t, "sparc") || (arch_is(t, "mips") && !strstr(t, "el-"));
}
bool target_is_littleendian(char* t) { return !target_is_bigendian(t); }

/* Pass timing: always off.  A NULL context is ponyc's own "timing off",
   which every call accepts. */

typedef struct pass_timers_t pass_timers_t;
pass_timers_t* pass_timers_create(void) { return NULL; }
void pass_timers_free(pass_timers_t* t) { (void)t; }
void pass_timers_enable_table(pass_timers_t* t) { (void)t; }
bool pass_timers_set_json(pass_timers_t* t, const char* path)
{ (void)t; (void)path; fprintf(stderr, "ponyc-front: no pass timings in this build\n"); return false; }
void pass_timers_set_report_meta(pass_timers_t* t, bool ok, const char* triple)
{ (void)t; (void)ok; (void)triple; }
void pass_timers_start(pass_timers_t* t, const char* m, const char* p) { (void)t; (void)m; (void)p; }
void pass_timers_stop(pass_timers_t* t, const char* m, const char* p) { (void)t; (void)m; (void)p; }
bool pass_timers_report(pass_timers_t* t) { (void)t; return true; }

/* After 0.78.2 (on ponyc's main branch), more entry points into code
   generation and linking, which a front-end run never reaches, or for
   which "nothing to do" is the answer.  Pointer arguments are left
   untyped: C links them by name alone. */

bool gencall_is_inline(void* opt, void* reify, void* call)
{ (void)opt; (void)reify; (void)call; unreachable("gencall_is_inline"); return false; }
bool gencall_gc_routable(void* call, void* t, void* m)
{ (void)call; (void)t; (void)m; unreachable("gencall_gc_routable"); return false; }

/* Linking is never pending: nothing is generated to link. */
void* ponyc_take_pending_link(pass_opt_t* opt) { (void)opt; return NULL; }
bool ponyc_write_link_job(void* job, int fd) { (void)job; (void)fd; return false; }
void ponyc_abandon_link(void* job) { (void)job; }

/* Whether the target is another machine: its triple's architecture or
   OS differs from the host's. */
bool is_cross_compiling(pass_opt_t* opt)
{
  char* host = host_triple();
  char a[32], b[32];
  arch_of(opt->triple, a, sizeof a);
  arch_of(host, b, sizeof b);
  const char* oa = strchr(strchr(opt->triple, '-') ? strchr(opt->triple, '-') + 1 : opt->triple, '-');
  const char* ob = strchr(strchr(host, '-') + 1, '-');
  bool cross = strcmp(a, b) != 0 || oa == NULL || ob == NULL || strcmp(oa, ob) != 0;
  free(host);
  return cross;
}
