/*
 * ksu_loader.c — 在 root relay 内加载 ELS KernelSU 内核模块。
 *
 * 流程按 ELS load_ko 移植（P40 适配）：
 *   - 默认保留真实 __versions，导出 UND 留给内核做 CRC 校验（mode A）；
 *   - 仅未导出 import 用 P40 kallsyms 表做 SHN_ABS；
 *   - 空 __versions / LOADER_DROP_VERSIONS / LOADER_FORCE_ABS 回退旧 mode B；
 *   - this_module.init 若仍是旧 0x158 则改到 P40 的 0x160；
 *   - init_module(buf,len,ELS 参数串)。
 * 模块签名开关仍由 fops.c 的 LOAD_KSU sig_enforce 窗口负责；relay 已是
 * uid 0 + caps，不再重复 setresuid/gid（保持 P40 HKIP 链）。
 */
#define _GNU_SOURCE
#include <elf.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "common.h"
#include "ksu_loader.h"
#include "ksu_syms.h"
#include "ksu_exports.h"

#ifndef SYS_init_module
#define SYS_init_module 105
#endif

/* P40 5.10.43：do_init_module 读 mod->init 的偏移是 0x160（镜像已核对）。
 * 当前 P40 ELS 模块已按 0x160 编出；这里保留 0x158 旧模块的重定位修正。 */
#ifndef KSU_MOD_INIT_OFF
#define KSU_MOD_INIT_OFF 0x160ULL
#endif

static unsigned long ksu_lookup_sym(const char *name)
{
  for (int i = 0; i < (int)KSU_SYMS_COUNT; i++) {
    if (!strcmp(ksu_syms[i].name, name))
      return ksu_syms[i].addr;
  }
  return 0;
}

static int ksu_is_exported_sym(const char *name)
{
  for (int i = 0; i < (int)KSU_EXPORTS_COUNT; i++) {
    if (!strcmp(ksu_exports[i], name))
      return 1;
  }
  return 0;
}

static uint32_t ksu_env_u32(const char *name, uint32_t def)
{
  const char *v = getenv(name);
  if (!v || !*v)
    return def;
  return (uint32_t)strtoul(v, NULL, 0);
}

static const char *ksu_env_str(const char *name, const char *def)
{
  const char *v = getenv(name);
  return (v && *v) ? v : def;
}

static uint8_t *ksu_read_file(const char *path, size_t *plen)
{
  int fd = open(path, O_RDONLY | O_CLOEXEC);
  if (fd < 0)
    return NULL;
  struct stat st;
  if (fstat(fd, &st) != 0 || st.st_size <= 0) {
    close(fd);
    return NULL;
  }
  size_t len = (size_t)st.st_size;
  uint8_t *buf = (uint8_t *)malloc(len);
  if (!buf) {
    close(fd);
    return NULL;
  }
  size_t off = 0;
  while (off < len) {
    ssize_t r = read(fd, buf + off, len - off);
    if (r <= 0) {
      free(buf);
      close(fd);
      return NULL;
    }
    off += (size_t)r;
  }
  close(fd);
  *plen = len;
  return buf;
}

static int ksu_module_listed(const char *needle)
{
  int fd = open("/proc/modules", O_RDONLY | O_CLOEXEC);
  if (fd < 0)
    return 0;
  char buf[8192];
  ssize_t n = read(fd, buf, sizeof(buf) - 1);
  close(fd);
  if (n <= 0)
    return 0;
  buf[n] = 0;
  return strstr(buf, needle) != NULL;
}

int p40_ksu_load(uint64_t slide)
{
  const char *path = getenv("KSU_KO");
  if (!path || !*path)
    path = "/data/local/tmp/ksu.ko";

  uint32_t mgr_uid = ksu_env_u32("KSU_MANAGER_UID", 0);
  uint32_t allow_shell = ksu_env_u32("KSU_ALLOW_SHELL", 1);
  uint32_t fake_policy = ksu_env_u32("KSU_FAKE_POLICY", 1);
  uint32_t bitmap_enabled = ksu_env_u32("KSU_BITMAP_ENABLED", 1);
  uint32_t sr_stat_redirect = ksu_env_u32("KSU_SR_STAT_REDIRECT", 1);
  const char *su_domain = ksu_env_str("KSU_SU_DOMAIN", "auto");
  const char *su_path = ksu_env_str("KSU_SU_PATH", "/data/adb/su");
  const char *su_redirect = ksu_env_str("KSU_SU_REDIRECT_PATH", "/data/adb/su");
  const char *rebind = getenv("KSU_KSPS_REBIND_ADDR");
  const char *perm_domains = getenv("KSU_PERMISSIVE_DOMAINS");

  /* ELS release setup.sh parameter set (P40 flow): bitmap is mandatory for
   * policy_store, su/domain redirection keeps the ELS userland contract.
   * ksps_rebind_addr is optional: P40 exploit currently has no saved stock
   * policy address; pass it only when the caller supplies one. */
  char params[1024];
  int pn = snprintf(params, sizeof(params),
                    "allow_shell=%u lio_manager_uid=%u lio_fake_policy=%u "
                    "ksu_bitmap_enabled=%u su_domain=%s su_path=%s "
                    "su_redirect_path=%s sr_stat_redirect=%u",
                    allow_shell, mgr_uid, fake_policy, bitmap_enabled, su_domain,
                    su_path, su_redirect, sr_stat_redirect);
  if (perm_domains && *perm_domains && pn > 0 && (size_t)pn < sizeof(params)) {
    pn += snprintf(params + pn, sizeof(params) - (size_t)pn,
                   " permissive_domains=%s", perm_domains);
  }
  if (rebind && *rebind && pn > 0 && (size_t)pn < sizeof(params)) {
    pn += snprintf(params + pn, sizeof(params) - (size_t)pn,
                   " ksps_rebind_addr=%s", rebind);
  }
  if (pn < 0 || (size_t)pn >= sizeof(params)) {
    pr_warning("ksu: module params too long\n");
    return -1;
  }

  size_t len = 0;
  uint8_t *buf = ksu_read_file(path, &len);
  if (!buf) {
    pr_warning("ksu: read %s failed: errno=%d (%s)\n", path, errno, strerror(errno));
    return -1;
  }
  pr_info("ksu: %s (%zu bytes), slide=%#llx, params=\"%s\"\n", path, len,
          (unsigned long long)slide, params);

  Elf64_Ehdr *eh = (Elf64_Ehdr *)buf;
  if (memcmp(eh->e_ident, ELFMAG, SELFMAG) != 0 || eh->e_machine != EM_AARCH64) {
    pr_warning("ksu: %s is not an aarch64 ELF\n", path);
    free(buf);
    return -2;
  }
  Elf64_Shdr *sh = (Elf64_Shdr *)(buf + eh->e_shoff);
  char *shstr = (char *)(buf + sh[eh->e_shstrndx].sh_offset);
  Elf64_Shdr *symtab = NULL;
  char *strtab = NULL;
  int has_versions = 0;

  for (int i = 0; i < eh->e_shnum; i++) {
    if (sh[i].sh_type == SHT_SYMTAB) {
      symtab = &sh[i];
      strtab = (char *)(buf + sh[sh[i].sh_link].sh_offset);
    }
    const char *nm = shstr + sh[i].sh_name;
    if (!strcmp(nm, ".versions") || !strcmp(nm, "__versions")) {
      if (sh[i].sh_size) {
        has_versions = 1;
        if (getenv("LOADER_DROP_VERSIONS")) {
          pr_info("ksu: empty %s: 0x%llx bytes -> 0 (LOADER_DROP_VERSIONS)\n", nm,
                  (unsigned long long)sh[i].sh_size);
          sh[i].sh_size = 0;
          sh[i].sh_info = 0;
          sh[i].sh_entsize = 0;
        } else {
          pr_info("ksu: keep %s: 0x%llx bytes (kernel CRC check active)\n", nm,
                  (unsigned long long)sh[i].sh_size);
        }
      }
    }
  }
  if (!symtab) {
    pr_warning("ksu: no symtab in %s\n", path);
    free(buf);
    return -2;
  }

  /* this_module init 重定位 0x158 -> 0x160 */
  {
    Elf64_Sym *symv = (Elf64_Sym *)(buf + symtab->sh_offset);
    size_t symcnt = symtab->sh_size / sizeof(Elf64_Sym);
    int reloc_fixed = 0;
    for (int i = 0; i < eh->e_shnum; i++) {
      if (sh[i].sh_type != SHT_RELA)
        continue;
      const char *rnm = shstr + sh[i].sh_name;
      if (!strstr(rnm, "this_module"))
        continue;
      Elf64_Rela *ra = (Elf64_Rela *)(buf + sh[i].sh_offset);
      size_t n = sh[i].sh_size / sizeof(Elf64_Rela);
      if (sh[i].sh_entsize && sh[i].sh_entsize != sizeof(Elf64_Rela))
        n = sh[i].sh_size / sh[i].sh_entsize;
      for (size_t r = 0; r < n; r++) {
        unsigned long symidx = ELF64_R_SYM(ra[r].r_info);
        if (!symidx || symidx >= symcnt)
          continue;
        const char *snm = strtab + symv[symidx].st_name;
        if (strncmp(snm, "init_module", 11) != 0)
          continue;
        unsigned long old = ra[r].r_offset;
        if (old != (unsigned long)KSU_MOD_INIT_OFF) {
          ra[r].r_offset = KSU_MOD_INIT_OFF;
          pr_info("ksu: this_module init reloc: %#lx -> %#llx\n", old,
                  (unsigned long long)KSU_MOD_INIT_OFF);
          reloc_fixed++;
        }
      }
    }
    if (!reloc_fixed)
      pr_info("ksu: this_module init reloc already at %#llx (or not found)\n",
              (unsigned long long)KSU_MOD_INIT_OFF);
  }

  /* ELS mode A: keep __versions and leave exported imports SHN_UNDEF so the
   * kernel performs its real check_version()/check_modstruct_version().
   * Only non-exported imports are resolved via the P40 kallsyms table.  Empty
   * __versions (or LOADER_DROP_VERSIONS/LOADER_FORCE_ABS) falls back to the
   * legacy all-SHN_ABS path. */
  int legacy_abs = (getenv("LOADER_FORCE_ABS") != NULL) ||
                   (getenv("LOADER_DROP_VERSIONS") != NULL) || !has_versions;
  Elf64_Sym *syms = (Elf64_Sym *)(buf + symtab->sh_offset);
  size_t nsyms = symtab->sh_size / sizeof(Elf64_Sym);
  int nundef = 0, npatch = 0, nmiss = 0, nleft = 0;
  for (size_t i = 0; i < nsyms; i++) {
    if (syms[i].st_shndx != SHN_UNDEF || !syms[i].st_name)
      continue;
    const char *nm = strtab + syms[i].st_name;
    if (!*nm)
      continue;
    nundef++;
    if (!legacy_abs && ksu_is_exported_sym(nm)) {
      nleft++;
      continue;
    }
    unsigned long a = ksu_lookup_sym(nm);
    if (!a) {
      pr_warning("ksu: UNRESOLVED %s\n", nm);
      nmiss++;
      continue;
    }
    syms[i].st_shndx = SHN_ABS;
    syms[i].st_value = a + slide;
    syms[i].st_size = 0;
    npatch++;
  }
  pr_info("ksu: UND=%d patched=%d left_und=%d missing=%d mode=%s "
          "(table=%d exports=%d versions=%d)\n",
          nundef, npatch, nleft, nmiss, legacy_abs ? "legacy-abs" : "kernel-crc",
          (int)KSU_SYMS_COUNT, (int)KSU_EXPORTS_COUNT, has_versions);
  if (nmiss) {
    pr_warning("ksu: abort: %d unresolved symbols\n", nmiss);
    free(buf);
    return -3;
  }

  errno = 0;
  long rc = syscall(SYS_init_module, buf, len, params);
  int err = errno;
  if (rc == 0) {
    pr_success("ksu: module loaded (init_module OK), %s in /proc/modules: %d\n",
               "kernelsu", ksu_module_listed("kernelsu"));
    free(buf);
    return 0;
  }
  pr_warning("ksu: init_module failed: errno=%d (%s)\n", err, strerror(err));
  free(buf);
  return err ? -err : -4;
}
