#ifndef P40_KSU_LOADER_H
#define P40_KSU_LOADER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * 在内核模块加载空档（fops.c 的 LOAD_KSU GAP）调用。
 *
 * 调用前提由 fops.c 保证：
 *   - 当前进程已拿到 root cred；
 *   - SELinux 已 permissive（hvc3 fake policydb）；
 *   - 模块签名强制已由外层（LOAD_KSU 空档 disable/restore）处理。
 *
 * 环境变量（由 windows/一键root.bat 注入）：
 *   KSU_KO            模块路径，默认 /data/local/tmp/ksu.ko
 *   KSU_MANAGER_UID   管理器 uid（0 = lio_manager_uid=0）
 *   KSU_ALLOW_SHELL   1/0，默认 1
 *   KSU_FAKE_POLICY   1/0，默认 1
 *   KSU_BITMAP_ENABLED 1/0，默认 1（ELS policy_store 必需）
 *   KSU_SU_DOMAIN     默认 auto
 *   KSU_SU_PATH       默认 /data/adb/su
 *   KSU_SU_REDIRECT_PATH 默认 /data/adb/su
 *   KSU_SR_STAT_REDIRECT 1/0，默认 1
 *   KSU_KSPS_REBIND_ADDR  可选；P40 当前 exploit 未保存原厂 policy，默认不传
 *   LOADER_DROP_VERSIONS  可选，旧 mode-B 兜底（清 __versions）
 *   LOADER_FORCE_ABS      可选，旧 mode-B 兜底（所有 UND→SHN_ABS）
 *
 * 默认走 ELS mode A：保留真实 __versions，导出 import 留给内核 CRC 校验；
 * 仅未导出 import 通过 P40 kallsyms 表做 SHN_ABS。当前 P40 ELS ko 的 130 个
 * UND 全为导出符号，所以正常路径不会改任何 UND。
 *
 * slide = 本次 boot 的 KASLR slide（fops.c 的 kaslr_slide）。
 * 返回 0 成功（init_module 返回 0）；负值失败。
 */
int p40_ksu_load(uint64_t slide);

#ifdef __cplusplus
}
#endif

#endif /* P40_KSU_LOADER_H */
