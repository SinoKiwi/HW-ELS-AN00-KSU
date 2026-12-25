# kernel/ — 内核源码与构建输入

## 文件

| 文件                                          | 说明                                         | SHA-256                                                            |
| ------------------------------------------- | ------------------------------------------ | ------------------------------------------------------------------ |
| `LIO-AL00_HarmonyOS4.2.0_Opensource.tar.gz` | HarmonyOS 4.2.0 / Linux 5.10.43 内核源码归档     | `444489ee36bb3816462932b7c1414943c83b35f61f382ffd438a33519a8f3d25` |
| `kernel-out-prepared.tar.gz`                | 已配置输出树（含 `.config`、`Module.symvers` 等）     | `dad37da2de749d80c9161dbac15e747336e1d67eff0c6dc3d0e6a057a48178cf` |
| `flaskinc.tar.gz`                           | SELinux `flask.h` / `av_permissions.h` 构建头 | `72740b46b6eaf07a72b590d1b5ca8d35030d96b6576d5150408d70c20ec26a42` |

## 说明

- 归档文件名中的 **LIO-AL00** 是上游 HarmonyOS 4.2.0 开源内核的原始名称。
  **未包含在内**，可自行在consumer.huawei.com/en/opensource下载；<u>**P40 Pro本身的4.2源码已申请但暂未发布(2026.12.22)**</u>。
- WLZ 的上游构建说明要求使用这份 4.2.0 源树（`struct mutex` 为 32 字节），
  不要使用带 `CONFIG_HW_VIP_THREAD` 字段的其它内核副本；说明见
  `kernelsu/wlz-kernelsu-source.tar.gz` 内
  `wlz-src-current/README.md:124-127`。
- 解压后的内核源码路径为 `Code_Opensource/kernel`；`KSRC` 不能含空格，
  必要时 bind mount 到 `/root/ksrc42`。
- `kernel-out-prepared.tar.gz` 解压得到 `out/`；`flaskinc.tar.gz` 解压得到
  `flaskinc/`。二者供 `src/kmod/build_ko42.sh` 的 `OUT` 和 `FLASK_INC` 使用。
- P40 的目标配置、导出符号 CRC 和全量 kallsyms 在包根 `data/`：
  `data/config.txt`、`data/Module.symvers`、`data/kallsyms.txt`。
  `out/.config` 是经 LIO 源码 `olddefconfig` 规范化后的构建配置，不保证与
  `data/config.txt` 逐字节相同；`KCFLAGS` 需补 `CONFIG_HW_RTG_SCHED` 和
  `CONFIG_SCHED_STAT_YIELD`。`out/Module.symvers` 含同一组 12,565 条 P40 CRC
  （行尾可能带 tab，与 `data/Module.symvers` 文件哈希不同）。
- 这里的源码用于编译 `bin/ksu/ksu.ko`，不是用来构建完整 boot image。

具体命令见包根目录 `BUILD.md` 第 2、4 节；`.ko` 的配置、CRC 与 kallsyms
核对细节见第 4.3–4.9 节。
