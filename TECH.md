# TECH — P40P-ELS-AN00-Full 技术说明

本文记录最终包的关键实现、编译/运行约束和每条路径对应的源码行号。所有路径均相对于
本包根目录；`kernelsu/wlz-kernelsu-source.tar.gz` 内的成员路径以
`wlz-src-current/...` 表示。

## 1. 设备与代码范围

- 设备：P40 Pro，型号 **ELS-AN00**，Kirin 990 5G，HarmonyOS 4.2，Linux 5.10.43。
- exploit 源码只保留实际使用的 target：
  `src/src/targets/P40-ELS-AN00/`；
  默认构建 target 和目标选择分别见 `src/Makefile:2`、`src/Makefile:134`。
- 目标配置头通过 `-DTARGET_CONFIG_H="targets/$(PROJECT)/target.h"` 注入，见
  `src/Makefile:167`。
- WLZ KernelSU 源码、用户态、工具和说明压缩在`kernelsu/wlz-kernelsu-source.tar.gz`；其中上游 WLZ/HBN/LIO 名称不改，以保证`kmod` 构建、符号和 ABI 一致。

## 2. 临时 root 与 SELinux 提权链

1. exploit 的 root stage 入口在 `src/src/targets/P40-ELS-AN00/fops.c:558`
   （`rootsvc: stage enter`）。
2. worker 在两次 `setresuid(0)` 之前先执行 `setresgid(0)` 与补充组设置，位置在
   `fops.c:756`、`fops.c:763-765`；第一次 `setresuid(0)` 为 `fops.c:790`，
   第二次修复 live cred 的 `setresuid(0)` 为 `fops.c:806`。
3. r2 之后 worker 不再直接 relay/exec，而是等待 parent 清 `checkroot_ref` 的 ack，
   见 `fops.c:809-821`。
4. SELinux 不是改原厂 policydb，而是把 policy 指向 page-backed 假 policydb；
   parent 在 `fops.c:1977` 调用 `hvc3_fake_policydb()`，成功后
   `fops.c:1988` 打印 `rootsvc: hvc3 permissive live`。
5. 任何 SELinux/提权路径改动都应保持：worker 的 r1/r2 只在 fake-cred 窗口内执行；
   `cred_jar` 恢复和 live cred 固定（immortal usage）不能省略，原因见
   `fops.c:1890-1937` 的注释与操作。

## 3. checkroot_ref（SETIDS）清零

- P40 地址常量在 `src/src/targets/P40-ELS-AN00/target.h:200-207`：
  `selinux_state @ 0x03e13ac8`，`checkroot_ref @ 0x03e16fc4`，相对偏移
  `+0x34fc`，大小 16 字节；`fops.c:201-204` 用两个 `_Static_assert` 固定该布局。
- 清零实现 `clear_checkroot_ref()` 在 `fops.c:210-237`：用
  `configfs_write_once` 写 16 字节零，再用 `configfs_read_once` 回读两个 u64 并
  要求全零，成功后打印
  `checkroot_ref cleared addr=... bytes=16`（`fops.c:234-235`）。
- P40 的 configfs 原语只在 parent 可用，因此采用共享内存握手：
  - worker 在 `fops.c:806-821` 等 `checkroot_done`，失败时
    `fops.c:816-820` 终止，不 fork relay/exec；
  - parent 在两条 r2 路径（`fops.c:1890-1917` 与 `fops.c:1918-1937`）调用
    `clear_checkroot_ref` 并 release-store `checkroot_done`（`fops.c:1912-1915` /
    `fops.c:1933-1936`）；
  - LOAD_KSU 再次检查：`fops.c:2002-2006`，失败时在 `fops.c:2073-2074` 记录
    `ksu: LOAD_KSU skipped: checkroot_ref clear failed`，不进入 GAP。
- 参考来源：HBN 仓库 `seele0019/CVE-2026-43499-HBN-AL10-KernelSU` 的最新提交
  `f657713`（`payload/hbn_rw.c` 的 SETIDS 清理）；P40 的绝对地址和 parent/worker
  交互是本地适配，不能直接套用 HBN 地址。

## 4. KSU 加载（mode A / GAP）

- GAP 位置在 `fops.c:1996-2075`。关闭 `sig_enforce` 后，supervisor 通过 pshm 让
  root relay 执行
  `/data/local/tmp/ksu/ksu_load_run 0x<slide>`（`fops.c:2024-2033`），
  等待 `run_done` 后再恢复 `sig_enforce`（`fops.c:2070-2072`）。
- `KSU_LOAD_WAIT_MS` 默认 300000 ms，范围 1000..3600000（`fops.c:2038-2044`）。
- loader 参数与环境在 `src/src/targets/P40-ELS-AN00/ksu_loader.c:117-147`：
  `KSU_KO`、`KSU_MANAGER_UID`、`KSU_ALLOW_SHELL`、`KSU_FAKE_POLICY`、
  `KSU_BITMAP_ENABLED`、`KSU_SU_DOMAIN`、`KSU_SU_PATH`、`KSU_SU_REDIRECT_PATH`、
  `KSU_SR_STAT_REDIRECT`，以及 `KSU_PERMISSIVE_DOMAINS`；
  mode A 的 `__versions`/UND 处理说明在 `ksu_loader.c:243`。
- `ksu_load_run` 由 `ksu_loader.c` + `ksu_loader_run.c` 构建：
  `src/Makefile:188-195`，目标 `ksu_load_run` 在 `src/Makefile:191`。
  最终产物的 SHA-256 为
  `1c01c265637f4d1bae983cbff3862fcc1af1ee6b4fa9b3db520e3f67a42c3283`。
- 内核模块的编译说明在归档内
  `wlz-src-current/src/kmod/build_ko42.sh:13-53`：`KSRC`、`OUT`、`CLANG_BIN`、
  `FLASK_INC`，并以 `CONFIG_KSU=m CONFIG_KSU_TRACEPOINT_HOOK=y
  CONFIG_KSU_SELINUX_BITMAP=y` 构建。
- 模块 `policy_store.c` 的参数
  `policy_store` / `permissive_domains` 定义见归档内
  `wlz-src-current/src/kmod/selinux/bitmap/policy_store.c:93-117`。

## 5. KSU userland、su 与权限收敛

- `root.py` 的 KSU userland 安装从 `windows/root.py:106-199` 开始：
  推 `ksud`、`ksud.real`、`su_fdchan`、`ksuinit`，并用 hu 安装到
  `/data/adb/ksu/bin`、`/data/adb/su`，设置 0711/0700/0755 和标签。
- 关键权限与标签脚本在 `bin/ksu/fix_perms.sh:8-30`：
  - 第 8 行 `/data/adb` 0711；
  - 第 9-10 行 `/data/adb/ksu` 0700、`ksu/bin` 0755；
  - 第 13-16 行 `/data/adb`、`/data/adb/su`、`su_fdchan`、`ksud`、`ksud.real`
    的 `system_file`/`ksu_file` 标签；
  - 第 25-30 行 chown/chmod 与 `ksud`/su/resetprop 软链接。
    这些操作必须经 su/system_server 域执行，不能只在 toolbox 域 `chcon`，
    原因见 `fix_perms.sh:2-3` 与 `root.py:150-154`。
- `/data/adb/su`、`su -c id`、`su 2000 -c id` 三项验证在
  `root.py:162-179`；其中 `su 2000` 是 ZygiskNext 分享/Normal 路径所需。
  `/data/adb/su` 不存在或标签不正确时，先看 `root.py:160-161` 的 `ls -lZ` 输出。
- UAPI 配对检查在 `root.py:155-159`：`ksud --self-check` 必须报告
  `uapi_version=7`；管理器版本是 KernelSU v3.3.2 / UAPI7。不满足时不执行软重启，
  以避免 UAPI6/7 混装。

## 6. POST_INS_ROUTE：insmod 后 hu 自动路由到模块 su

- 触发逻辑在 `src/src/targets/P40-ELS-AN00/relay.c:232-235`：仅在
  `POST_INS_ROUTE == "1"` 且 `/proc/modules` 含 `kernelsu` 时生效。insmod 前
  仍走 holder；模块加载后走模块 su；不静默回退到 holder。
- 路由执行在 `relay.c:240-252`：子进程复位 `attr/exec`、切到 uid/gid 2000，
  然后依次尝试 `/data/adb/su -c <cmd>` 和
  `/data/local/tmp/ksu/su_fdchan -c <cmd>`。
- `hu -c` 的入口在 `relay.c:479-481`（先走 `@cat` 原生只读命令，再判断路由）；
  TTY 入口在 `relay.c:352-353`，用模块 su 启动 `exec /system/bin/sh -i`。
- hu/relay 的抽象套接字名统一为 `els_hu_v3`：
  `hu.c:25`、`relay.c:172`；最终 `bin/hu` 与 `bin/cve-2026-43499` 同步重编。
- Windows 侧：
  - 环境默认与传递：`windows/root.py:22-24`、`root.py:306-313`；
  - insmod 前预推过渡 su：`root.py:289-294`；
  - 检查路由上下文：`root.py:346-347`，正常应为
    `u:r:system_server:s0`；
  - bat 默认/传递/预推：`windows/root.bat:18`、`:102-104`、`:119`。
- 设计目的来自 HBN 的 post-insmod hand-off：模块接管后不再使用 holder 的
  `priv su`/`priv avcback`，避免再次累计 SETIDS、临时策略或 shell-domain setattr
  问题；P40 采用 `su_fdchan` 的 `su_domain=auto` 作为模块入口。
- `POST_INS_ROUTE=0` 可显式回退旧 holder 路径；路由失败时 `hu` 返回错误而不是
  自动回退。`@cat` 原生只读命令不经过 shell，仍由 relay 处理。

## 7. SELinux permissive 域与 Vector 健康

- `KSU_PERMISSIVE_DOMAINS` 的 P40 最终值见 `windows/root.py:306-313`：
  `init,toolbox,zygote,system_server,shell,dex2oat,installd`。
- 模块侧的 permissive 域解析在归档内
  `wlz-src-current/src/kmod/selinux/bitmap/policy_store.c:93-117`；
  `permissive_mode`/`permissive_domains` 控制 4 域精准放宽或全量兜底。
- WLZ late-load 下 `ksud` 无法应用 `sepolicy.rule`（曾见 `apply 0/21`/`0/12`），
  Vector 的 `hasSePolicyErrors()` 会把 dex2oat 相关的缺失判为
  `status_degraded`；因此显式加入 `shell`、`dex2oat`、`installd`，并保持
  `untrusted_app` **不加入**。`untrusted_app -> dex2oat_exec` 保持拒绝是 Vector
  健康检查的要求，不能为了“更宽”而放开。
- Vector 与 LSPosed 的框架切换：两者都依赖 Zygisk 层，本包不内嵌模块，也不能让
  两套框架同时激活；切换时只启用一个，并清理另一方残留。Vector 的通知/管理器
  路径 `com.android.shell/.BugreportWarningActivity` 是官方路径，不应当因为
  权限修复脚本而破坏。

## 8. 软重启、lspd 与 ZygiskNext

- `root.py` 先清理 `/data/adb/lspd` 并杀 lspd：
  `windows/root.py:196-199`；bat 对应位置 `root.bat:191`。
- 通过普通 adb shell 的 `/data/adb/su -c` 执行模块 `ksud soft-reboot`：
  `root.py:205-214`（尝试前先处理 `/dev/.dd_done`），bat 对应
  `root.bat:193`。不能从 exploit/holder cgroup 调软重启，否则可能黑屏或卡顿；
  注意 `root.py:208-211` 的上下文要求和注释。
- `su_fdchan` 支持数字目标 UID，用于 `su 2000`/ZygiskNext 分享和 MT 管理器的
  su 兼容入口。最终 `su_fdchan` SHA-256 为
  `97819ad5753cc9d6ab6f142fa970066b4cb1ad459cfb71d63b83a0353bb752aa`。

## 9. 已回退的管理器加载修复

- 最终 `windows/root.py` 与 `windows/root.bat` 不再包含：
  `svc power stayon`、`KEYCODE_WAKEUP`、`monkey` 自动预启动管理器、
  `threading` 进度线程或 `stay_on_while_plugged_in` 恢复逻辑。
- 可直接核对：`root.py:249-321` 只有重启等待、推文件、KSU 环境准备和同步
  `out = shell(run_cmd)`（`root.py:321`）；bat 中也没有 stayon/wake/monkey 行。
  `root.py:321` 的同步执行替代了之前的进度线程。
- 该回退不删除后续功能：checkroot、POST_INS_ROUTE、su 预推、权限修复、lspd 清理
  和软重启仍在上面的行号所指出现在脚本中。

## 10. ELS 命名与 ABI 例外

- 实际用于 P40 的 target/脚本已改为 ELS：
  - `target.h:5,9,122`（ELS-AN00、`els_kirin990_v5.10-43`、`ELS_DRAM_PHYS_BASE`）；
  - `hu.c:25` / `relay.c:172` 的 `els_hu_v3`；
  - `vmemmap.c:25-45` 的 `ELS_SECTION_*` / `els_section_entry` / `els_va_page_ok`；
  - `ksu_loader.c:243` / `ksu_loader.h:32` 的 ELS mode A 说明。
- 必须保留的 ABI 名称：
  - `ksu_loader.c:140` 的内核参数串仍为
    `lio_manager_uid=%u lio_fake_policy=%u`；`ksu_loader.h:20` 的说明也保留
    `lio_manager_uid`，因为这是已编译 `ksu.ko` 的参数名，改掉会导致加载参数失效。
  - `bin/ksu/ksu.ko` 内部符号、`wlz-kernelsu-source.tar.gz` 中的 WLZ/HBN/LIO
    上游名、`kernel/LIO-AL00...` 的源文件名均不重命名。
- `kernel/` 的源码不是 P40 专属运行时代码，按用户要求不做 ELS 改名。

## 11. 参考来源索引

| 本包部分                                            | 参考来源                                                                        | 本包对应位置                                                                                |
| ----------------------------------------------- | --------------------------------------------------------------------------- | ------------------------------------------------------------------------------------- |
| CVE-2026-43499 exploit、rootsvc/hvc3、configfs 原语 | IonStack-HW 上游（`qwe28256/IonStack-HW`）+ P40 target 适配                       | `src/src/targets/P40-ELS-AN00/`，核心入口 `fops.c:558,1977-1988`                           |
| checkroot_ref 清零与 post-insmod 路由概念              | HBN-AL10 KernelSU，`seele0019/CVE-2026-43499-HBN-AL10-KernelSU` 提交 `f657713` | `fops.c:201-237`、`fops.c:806-821`、`relay.c:211-288`                                   |
| KSU 内核模块、用户态、构建脚本                               | WLZ KernelSU 适配源码                                                           | `kernelsu/wlz-kernelsu-source.tar.gz` 内 `wlz-src-current/`；`kmod/build_ko42.sh:13-53` |
| 4.2.0 / 5.10.43 内核 ABI 源树                       | HarmonyOS 4.2.0 开源内核（LIO-AL00 名称保留）                                         | `kernel/LIO-AL00_HarmonyOS4.2.0_Opensource.tar.gz`                                    |
| clang 12.0.7/r416183b1 工具链                      | Huawei 开源工具链归档                                                              | `tools/linux-x86-refs_heads_android12-release-clang-r416183b1.tar.gz`                 |
| KSU 管理器/UAPI7 官方用户态                             | KernelSU v3.3.2                                                             | `bin/ksu/KernelSU-v3.3.2.apk`、`ksud.real`、`ksud.standalone`、`ksuinit`                 |
| Magisk ADB 资产                                   | 现有 Magisk ADB 资产逐文件复制                                                       | `magisk-adb/`                                                                         |
| Vector/LSPosed/ZygiskNext                       | 第三方模块，未随包分发                                                                 | 通过设备侧模块和管理器启用；二者不能同时共存                                                                |

## 12. 已知风险与排查顺序

1. 先确认 `bin/hu` 和 `bin/cve-2026-43499` 是同一构建批次的 `els_hu_v3`：
   若只更新其中一个，`hu` 会连接失败；从本包 `bin/` 整组使用即可。
2. `checkroot_ref cleared` 未出现时不要继续；查看 `exp.log` 中
   `checkroot_ref reset ...`，确认 parent configfs 写入和 worker 握手。
3. `hu route context` 不是 `u:r:system_server:s0`：
   - 若路由本应开启，检查 `POST_INS_ROUTE=1`、`/proc/modules` 的 kernelsu、
     `/data/adb/su` 或 `/data/local/tmp/ksu/su_fdchan`；
   - 紧急回退设 `POST_INS_ROUTE=0`。
4. `/data/adb/su` 不可访问时看 `root.py:160-161` 的 `ls -lZ`；必须经
   su/system_server 域运行 `fix_perms.sh`，不要只做 toolkit 域 `chcon`。
5. 软重启后管理器未打开或 ZygiskNext 未就绪时，先确认 lspd 清理和
   `/data/adb/su -c '/data/adb/ksu/bin/ksud soft-reboot'` 的上下文。
6. Magisk/KernelSU 的 tmpfs、模块 overlay 和持久清理路径见第 13 节与
   `USAGE.md` 第 8 节。

## 13. tmpfs、模块挂载与存储/清理路径

### 13.1 Magisk live 的临时层和持久层

`magisk-adb/setup.sh` 是把官方 `avd_setup.sh` 的临时 live 安装思路改到
“已有临时 root 的 P40”上：

- 临时传输目录：`RDIR=/data/local/tmp/magisk-adb`（`magisk-adb/setup.sh:14`）；
- 持久 Magisk 目录：`MAGISKBIN=/data/adb/magisk`（`:15`、`:192-211`）；
- 临时运行目录 `MAGISKTMP`：
  - P40 优先 `/debug_ramdisk`，用 `mount -t tmpfs` 挂载
    （`:147-150`）；
  - 无 `/debug_ramdisk` 时回退 `/sbin`，并在其上建 tmpfs（`:151-186`）；
  - `/debug_ramdisk/.magisk/worker` 也是 tmpfs（`:218-222`）；
- setup 模拟 post-fs-data 时，若 `/cache` 未挂载会临时 `mount -t tmpfs`
  （`:294-297`）；
- 模块安装使用 `magisk --install-module`，先进入
  `/data/adb/modules_update`，post-fs-data 再并入 `/data/adb/modules`
  （`:278-281`）；模块的 `system/` 覆盖由启动阶段 Magic Mount 合成；
- 持久目录包括 `/data/adb/modules`、`/data/adb/modules_update`、
  `/data/adb/post-fs-data.d`、`/data/adb/service.d`（`:194-196`）。

因此 Magisk 的 `/debug_ramdisk`、`/sbin`、`/cache` 属于**运行期挂载**，
重启后消失；`/data/adb/magisk`、`/data/adb/modules*` 才是需要手动清理的持久
文件。`setup.sh clean`（`:443-446`）只停止并删除 `/data/local/tmp/magisk-adb`
临时目录，不删除持久 Magisk；`:440` 也明确提示 `/data/adb/magisk` 与已安装
模块仍在。

### 13.2 KernelSU 的持久路径与模块 overlay

KernelSU（WLZ 方案）的持久用户态和模块路径：

- `/data/adb/ksu`（0700）及 `/data/adb/ksu/bin`（0755）：
  `ksud`/`ksud.real`、`ksuinit`、`su_fdchan` 等，见
  `windows/root.py:106-167` 和 `bin/ksu/fix_perms.sh:8-30`；
- `/data/adb/su` 是 sucompat 重定向入口，`sucompat.c` 默认值在
  `wlz-src-current/src/kmod/feature/sucompat.c:15`；`wlz-src-current/src/kmod/feature/su_redirect.c:39` 同样默认
  `/data/adb/su`；
- `/data/adb/ksud` 是到 `/data/adb/ksu/bin/ksud` 的链接，管理器可能写回实体，
  `fix_perms.sh:28` 会重建；
- `/data/adb/ksu/.allowlist` 是持久 root 授权/profile 表，
  定义见 `wlz-src-current/src/kmod/policy/allowlist.c:86`；
- `/data/adb/ksu/lib/libadbroot.so` 是 adb_root 功能库，
  见 `wlz-src-current/src/kmod/feature/adb_root.c:49`；
- `/data/adb/ksu/bin/enable_wd.sh` 是 WLZ 看门狗路径（完整包/可选），
  见 `wlz-src-current/src/kmod/hook/syscall_hook_manager.c:47`；
- WLZ 完整包可选路径还包含 `/data/adb/ksu/bin/guard_runtime.sh`、
  `/data/adb/ksu/bin/hu_rw`、`/data/adb/ksu/log`；本整理包的 `root.py` 不安装
  这些 guard/看门狗脚本。

模块存储：

- 已生效模块：`/data/adb/modules/<module-id>`；
- 待生效暂存：`/data/adb/modules_update/<module-id>`；
- 模块的 `system/` 是 overlay 的源目录，不是第二份独立安装；
- WLZ 的模块组合使用 `magic_mount_rs` 作为 metamodule，路径是
  `/data/adb/modules/magic_mount_rs`，并用
  `/data/adb/metamodule` 链接指向它
  （`wlz-src-current/release_sdcard/internal/root_setup.sh:178-179`）；
- Zygisk/LSPosed 模块目录名为 `zygisksu`、`zygisk_lsposed`、`zygisk_vector`
  （`wlz-src-current/release_sdcard/internal/root_setup.sh:154,168-169`）；运行状态还包括
  `/data/adb/lspd`、`/data/adb/zygisksu`。

WLZ 的模块挂载使用 **Magic Mount-rs v4.2.1（tmpfs + bind mount，无 loop 设备）**
（见 `kernelsu/wlz-kernelsu-source.tar.gz` 内
`wlz-src-current/docs/HBN偏差审计.md:20` 及 README 的模块生态说明）。因此：
持久文件是模块目录本身；启动时在 mount namespace 中合成的 `system` 视图、
tmpfs 和 bind 挂载都是运行期的，没有需要单独删除的持久 overlay upper/work
目录。删除模块目录后，需要重启或软重启让旧挂载视图消失。

### 13.3 清理算法的权威参考

WLZ 完整包 `wlz-src-current/release_sdcard/internal/root_clean.sh` 是清理语义的参考实现：

- 恢复管理器 cache 权限（`:28-33`）；
- 清理 `/data/local/tmp`，保留 Shizuku 运行文件（`:37-47`）；
- 删除 `/data/adb` 下除目录本身外的全部内容（`:49-55`）；
- 保留 `/data/adb` 并设置 0711（`:57-59`）；
- 保留 `/sdcard/KernelSU` 和管理器 APK（`:61-67`）；
- 最后 `reboot`（`:69-71`）。

本整理包没有内置 `clean.sh`；用本文 `USAGE.md` 第 8 节的等价手动命令即可。
清理时必须满足：

1. **临时 root 仍有效**（先从 `/data/adb/su` 或本包重新提权）；
2. 删除目标只限 `/data/adb` 下的 root 运行时/模块，以及
   `/data/local/tmp` 的暂存文件；
3. 保留 `/data/adb` 目录本身（0711），保留管理器应用数据
   （`/data/user_de/0/<pkg>`、`/data/user/0/<pkg>`）；
4. 管理器 cache `main.jar` 只恢复 0700/0600 权限，不删除；
5. Magisk/KSU 的 tmpfs、Magic Mount、overlay/bind 视图靠重启消失，不要删除
   `/debug_ramdisk`、`/sbin`、`/cache` 等系统目录本身。

### 13.4 运行期临时文件

- `/data/local/tmp/cve.so`、`/data/local/tmp/exp64`、`/data/local/tmp/hu`、
  `/data/local/tmp/ksu/`：本包 `root.py` 的推送暂存（`root.py:270-294`）；
- `/data/local/tmp/magisk-adb`：Magisk live 的推送暂存（`magisk-adb/setup.sh:14`）；
- `/dev/.hagisk_dev`：exploit 的 root relay 运行期目录，位于 devtmpfs；
- `/dev/.dd_done`：root.py 在软重启前创建的运行期链接（`root.py:205-207`）；
- `/data/adb/su_cmd.log`：su 客户端可能生成的命令日志，清理 `/data/adb` 时可一起删。

这些临时文件/链接不需要跨启动保留；普通重启后 devtmpfs 和临时挂载会重建。
