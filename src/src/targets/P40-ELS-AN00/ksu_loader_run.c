/*
 * ksu_loader_run.c — 独立小入口：在 root relay 里调用同一份 p40_ksu_load()。
 *
 * 为什么需要它：exploit 的 supervisor 进程是 shell（uid 2000、无 CAP_SYS_MODULE），
 * 直接 init_module 会 EPERM；fork 出来的 worker / relay 才是 uid 0 + 全 caps。
 * 由 supervisor 通过 pshm 命令通道让 relay 执行本程序，环境变量沿用 exploit 的
 * KSU_* 名称（relay 是 fork 出来的，继承 ENVSTR+KSUENV）。
 *
 * 用法: ksu_load_run <slide_hex>       (或用环境变量 KSU_SLIDE)
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "ksu_loader.h"

/* utils.h (经 ksu_loader.c 的 common.h) 里 extern；独立链接需要一份定义。 */
FILE *g_logfile = NULL;

int main(int argc, char **argv)
{
  uint64_t slide = 0;
  if (argc > 1) {
    slide = strtoull(argv[1], NULL, 0);
  } else {
    const char *s = getenv("KSU_SLIDE");
    if (s)
      slide = strtoull(s, NULL, 0);
  }
  return p40_ksu_load(slide) == 0 ? 0 : 1;
}
