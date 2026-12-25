# P40P-ELS-AN00-Full

**P40 Pro / ELS-AN00 / HarmonyOS 4.2 / Linux 5.10.43 临时 root + Magisk + KernelSU LKM 完整整理包。**

> 仅用于自有设备的安全研究与研究性维护。临时 root 会削弱系统安全边界，
> 完整重启后模块和临时 root 消失；请自行评估设备、数据和账号风险。

## 1. 当前状态

- exploit 只保留 P40 实际使用的 `P40-ELS-AN00` target；
- KSU 模块为 WLZ 适配的 UAPI7 版本（`KernelSU-v3.3.2.apk` / `ksu.ko`）；
- 已包含 `checkroot_ref`（SETIDS）清零、`POST_INS_ROUTE` 路由、权限标签修复、
  lspd 清理、软重启、ZygiskNext `su 2000` 分享支持等最终改动；
- **最终二进制已重新编译**。

## 2. 目录

| 路径               | 内容                                                                                                                                    |
| ---------------- | ------------------------------------------------------------------------------------------------------------------------------------- |
| `bin/`           | 最终可执行文件：`cve-2026-43499`、`cve-exp64`、`hu`、KSU `ksu.ko`、`ksu_load_run`、`ksud`/`ksud.real`、`su_fdchan`、`ksuinit`、管理器 APK、`fix_perms.sh` |
| `windows/`       | `root.py`、`root.bat`；不含 `logs/`                                                                                                       |
| `magisk-adb/`    | 原样复制的 Magisk ADB 资产与 `setup.sh`                                                                                                       |
| `src/`           | 最终 exploit 源码，只含 `P40-ELS-AN00` target；可重新编译                                                                                          |
| `kernelsu/`      | 压缩的 WLZ KernelSU 源码、工具和文档（`wlz-kernelsu-source.tar.gz`）                                                                               |
| `kernel/`        | 压缩的内核源码、已准备输出树 `out` 与 `flaskinc`                                                                                                     |
| `data/`          | P40 构建/核对数据：`config.txt`、`Module.symvers`、`kallsyms.txt`、`p40-target.h`、`kernel-info.txt`                                             |
| `tools/`         | 难以获取的 clang r416183b1 工具链；其它易得工具见 `tools/README.md`                                                                                   |
| `EXPLANATION.md` | 本文件                                                                                                                                   |
| `TECH.md`        | 技术说明、关键路径和源码行号：**仅最近改动说明，非完整记录**                                                                                                      |
| `USAGE.md`       | 使用方法和参数                                                                                                                               |
| `BUILD.md`       | 编译环境、源码包和命令                                                                                                                           |

最终二进制校验值见 `bin/SHA256SUMS.txt`；压缩源码/工具校验值见根目录
`SHA256SUMS.txt`。

> `bin/` 不单独放本地 `cve.so` 别名文件；运行时 `root.py` 会把
> `bin/cve-2026-43499` 推送到设备并命名为 `/data/local/tmp/cve.so`。

## 3. 快速使用

从包根目录执行：

```powershell
python windows\root.py rounds=5 force ksu
```

或：

```bat
windows\root.bat rounds=5 force ksu
```

`POST_INS_ROUTE` 默认是 `1`；需要回退旧的 holder 路径时：

```powershell
$env:POST_INS_ROUTE = "0"
python windows\root.py rounds=5 force ksu
```

详细步骤、参数、日志关键字，以及 Magisk/KernelSU 的 tmpfs、模块 overlay、
持久目录和清理命令，见 [USAGE.md](USAGE.md)；其中第 8 节是存储/清理路径专节。

## 4. 功能摘要

- CVE-2026-43499 futex-PI 临时提权；HKIP setresgid/setresuid(0) 后清
  `checkroot_ref`（16 字节）并回读校验，防止系统设置误报“本设备被 root”；
- root relay 内加载 WLZ `ksu.ko`，经 `ksu_load_run` 走 mode A/参数加载；
- 4 域精准 SELinux permissive（额外加入 `shell`/`dex2oat`/`installd`，
  不加 `untrusted_app`）；Vector 健康检查与 dex2oat 依赖该边界；
- `ksud` wrapper + `ksud.real` + `su_fdchan`，安装 `/data/adb/su` 与
  `/data/adb/ksu/bin`，修复 `/data/adb` 权限和 system_file/ksu_file 标签；
- insmod 后 `hu` 路由到模块 su（默认 `POST_INS_ROUTE=1`）；
- 清理 `/data/adb/lspd`，由普通 adb shell 通过模块 su 执行 `ksud soft-reboot`；
- Vector 与 LSPosed 可以通过切换模块使用，但**不能同时作为两套 Zygisk
  框架共存**；本包不内嵌 Vector/LSPosed 模块。

## 5. ELS 命名与保留的上游名字

只把实际在 P40 上执行的代码中的机型来源标识统一为 ELS：

- `src/src/targets/P40-ELS-AN00/` 中被 P40 使用的 target 注释/字符串由
  `WLZ/HBN/LIO/ALN` 改为 `ELS`；
- `hu`/relay 的抽象套接字从 `wlz_hu_v3` 改为 `els_hu_v3`，最终 `hu` 与
  `cve-2026-43499` 已同步重编译；
- `vmemmap.c` 中实际用于 P40 的 `WLZ_SECTION_*`/`wlz_*` 符号改为
  `ELS_SECTION_*`/`els_*`；
- `windows/root.py`、`root.bat` 的 `WLZ`/`HBN` 提示改为 `ELS`。

以下名称是上游/ABI 标识，**故意保留**，否则会破坏内核源码、模块或编译链：

- `kernel/` 中 LIO-AL00 的 HarmonyOS 4.2 内核源码及其文件名/内部路径；
- `kernelsu/wlz-kernelsu-source.tar.gz` 内 WLZ/HBN/LIO 的上游源码名与目标名；
- `ksu_loader.c` 中发给内核模块的参数名 `lio_manager_uid`、`lio_fake_policy`；
- 内核模块 `ksu.ko` 内的 WLZ/HBN/LIO 上游符号（不在本包源码改动范围内）。

参考来源和这些例外的技术依据见 [TECH.md](TECH.md)。

## 6. 参考来源

| 模块                                   | 来源/说明                                                                                                                                                                                                       |
| ------------------------------------ | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| exploit 基础框架与 CVE-2026-43499         | [IonStack-HW](https://github.com/qwe28256/IonStack-HW)（IonStack-HW 上游 + P40 适配）                                                                                                                             |
| `checkroot_ref` 清零与 post-insmod 路由思路 | [HBN-AL10 KernelSU](https://github.com/seele0019/CVE-2026-43499-HBN-AL10-KernelSU)，提交 `f657713`；P40 地址与 configfs parent/worker 握手为本包适配                                                                      |
| KernelSU 内核模块、用户态、构建脚本               | [WLZ-AN00 KernelSU](https://github.com/kknong/KernelSU-WLZ-AN00) 适配源码，压缩文件 `kernelsu/wlz-kernelsu-source.tar.gz`；模块最终产物 `ksu.ko` SHA-256 `e8991be590bca1856a39fd3fb6f5fbc086af7d18b76f5576c5f652b2edee5aa5` |
| 内核源码/ABI 基础                          | `LIO-AL00_HarmonyOS4.2.0_Opensource.tar.gz`（HarmonyOS 4.2.0，内核 5.10.43）；WLZ README 明确要求使用该 4.2.0 源码树，不使用带 `CONFIG_HW_VIP_THREAD` 的其它内核副本                                                                    |
| 内核编译工具链                              | `clang r416183b1`（`tools/linux-x86-refs_heads_android12-release-clang-r416183b1.tar.gz`）                                                                                                                    |
| KernelSU 管理器/官方用户态                   | [Official KernelSU](https://github.com/tiann/KernelSU) v3.3.2（UAPI7）；`ksud.real`/`ksud.standalone`/`ksuinit` 与管理器 APK                                                                                       |
| ZygiskNext / Vector / LSPosed        | 第三方可选模块；本包不内嵌；Vector 管理器路径使用官方 `com.android.shell/.BugreportWarningActivity` 方案，与本构建脚本的 `hu`/权限修复不冲突                                                                                                        |
| Magisk ADB 资产                        | `magisk-adb/` 是现有资产的逐文件复制（来自 [Magisk](https://github.com/topjohnwu/Magisk) 生态）                                                                                                                              |

## 7. 已知边界

1. `POST_INS_ROUTE=1` 且模块 su 路径不可用时，`hu` 会报错而不会回退 holder；
   此时可设 `POST_INS_ROUTE=0` 使用旧路径。首条 insmod 后命令的过渡 su
   由 `root.py` 预推到 `/data/local/tmp/ksu/su_fdchan`；`/data/adb/su` 存在时优先。
2. 管理器加载自动适配已回退：脚本不会自动修改 `stay_on_while_plugged_in`、
   不会发送 `KEYCODE_WAKEUP`，也不会自动打开管理器；进行 exploit 前请自行保证
   屏幕/系统处于可运行状态。
3. 临时 root 完整重启后失效；软重启用于加载模块 post-fs-data/services 和
   ZygiskNext，不能把临时 root 变成永久 root。
4. `/data/adb` 在 P40 上仍可能保持 `adb_data_file` 目录标签；本包通过 0711
   目录权限、su/ksud 文件标签及 `fix_perms.sh` 解决访问问题。
