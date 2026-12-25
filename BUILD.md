# BUILD — 编译方法、环境与参数

## 1. 工具和环境

### 易获取/系统自带

- Linux（推荐 Ubuntu 20.04/22.04 或 WSL2）；
- `make`、`gcc`、`flex`、`bison`、`bc`、`libssl-dev`、`libelf-dev`、
  `python3`、`adb`（Android platform-tools）；
- Android NDK **r29**：用于重编 exploit target；路径示例
  `/root/ndk/android-ndk-r29`；
- 可选：`binutils-aarch64-linux-gnu`（本包的内核符号核对需要
  `aarch64-linux-gnu-nm`/`objcopy`；若主机没有可用 LLVM 对应工具替代）。

### 包内硬获取工具

- `tools/linux-x86-refs_heads_android12-release-clang-r416183b1.tar.gz`
  - 目标内核模块使用的 clang 12.0.7 / Huawei r416183b1 工具链；
  - 解压后得到 `bin/`、`lib/` 等，`CLANG_BIN` 指向解压目录的 `bin`；
- `kernel/flaskinc.tar.gz`：SELinux flask 头文件；
- `kernel/kernel-out-prepared.tar.gz`：已准备内核输出树，含 `.config`、
  `Module.symvers` 和 generated 头。

NDK 可从 Android 官网下载；clang 归档已在 `tools/` 中，不能随意用 apt 的 clang
替代内核模块构建（目标 build 串要求 r416183b1）。内核模块构建还要使用
`data/config.txt`、`data/Module.symvers` 和 `data/kallsyms.txt`。

## 2. 解压源码和构建输入

以下命令在包根目录执行：

```bash
# WLZ KernelSU 源码（含 kmod、userspace、tools、docs）
tar -xzf kernelsu/wlz-kernelsu-source.tar.gz -C .

# 内核源码：归档顶层为 Code_Opensource/kernel
tar -xzf kernel/LIO-AL00_HarmonyOS4.2.0_Opensource.tar.gz -C kernel-src

# 已准备的输出树和 flaskinc
mkdir -p kernel-build
tar -xzf kernel/kernel-out-prepared.tar.gz -C kernel-build
tar -xzf kernel/flaskinc.tar.gz -C kernel-build

# clang r416183b1
mkdir -p toolchain
tar -xzf tools/linux-x86-refs_heads_android12-release-clang-r416183b1.tar.gz -C toolchain
```

典型路径：

```text
wlz-src-current/
kernel-src/Code_Opensource/kernel/
kernel-build/out/
kernel-build/flaskinc/
toolchain/bin/clang
```

> `kernel-src/Code_Opensource/kernel` 是用于 P40 模块的 4.2.0 / 5.10.43 ABI
> 基准源码。虽然归档名是 LIO-AL00，上游构建说明要求使用这份 4.2.0 源树
> （见归档内 `wlz-src-current/README.md:124-127`）；不要换成含
> `CONFIG_HW_VIP_THREAD` 字段的其它内核源码副本（会导致 struct mutex 40 字节）。
> 这里的“不要换源码”与 P40 `.config` 中保留 `CONFIG_HW_VIP_THREAD=y` 不矛盾：
> 源树、P40 config、KCFLAGS 三者必须成对使用。

## 3. 编译 exploit

```bash
cd src
make PROJECT=P40-ELS-AN00 \
  NDK_ROOT=/root/ndk/android-ndk-r29 \
  NDK_HOST_TAG=linux-x86_64 \
  EXP_NOSTATICPIE=1 \
  all
```

默认 `PROJECT` 已是 `P40-ELS-AN00`，也可省略 `PROJECT=`。产物在：

```text
src/build/P40-ELS-AN00/bin/cve-2026-43499
src/build/P40-ELS-AN00/bin/cve-exp64
src/build/P40-ELS-AN00/bin/hu
src/build/P40-ELS-AN00/bin/ksu_load_run
```

说明：

- `cve-2026-43499` 是 LD_PRELOAD `.so`；`cve-exp64`/`hu` 是内嵌的 EL0 载荷与
  root 客户端；`ksu_load_run` 是模块加载器；
- `make preload` 同时生成 `cve-2026-43499`、`cve-exp64`；`make hu` 生成 `hu`；
  `make ksu_load_run` 生成加载器（定义见 `src/Makefile:188-195`）；
- 构建环境不同（NDK 版本、路径、LTO/宿主链接器）会导致二进制哈希不同；
  本包提供的最终二进制对应 NDK r29；
- 本包 `bin/` 不放本地 `cve.so`；`root.py` 推送到设备时把
  `bin/cve-2026-43499` 复制成 `/data/local/tmp/cve.so`。

## 4. 编译 KernelSU 内核模块（`.ko`）

这一节是 P40 平台的重点。**不要直接使用 WLZ 自带的 `wlz_target.config` /
`wlz_build.config` 代替 P40 配置**：它们是 WLZ 目标（HarmonyOS 4.2.0.121）
配置；本包 P40 使用的是 `data/config.txt` 与 `data/Module.symvers`。

### 4.1 先认识 P40 构建数据

`data/` 中的文件是本包为 P40 准备的对照基准：

| 文件 | 内容 | 本包值 |
|---|---|---|
| `data/config.txt` | 从 P40 镜像 IKCONFIG 解出的 P40 `.config` | 222,020 字节；SHA-256 `e23039b3f5043d040f39fb26b2c1ea66486be120c0f60f9af8f3b8466bdbd78b` |
| `data/Module.symvers` | P40 导出符号 CRC | 12,565 条；SHA-256 `3e65493a2192560c85f1c9ff86a602f3272b1799f4d9225744560539f05081e7` |
| `data/kallsyms.txt` | P40 全量 kallsyms（未加 KASLR slide） | 206,331 行；SHA-256 `b490fc555d09ea7cdbec16674e7adef14d1270f8f1d8b1640a18ee444b30a34f` |
| `data/kernel-info.txt` | P40 关键偏移、地址、vermagic | `5.10.43 SMP preempt mod_unload modversions aarch64` |
| `data/gen_symvers.py` | 从 P40 镜像的 `__ksymtab`/`__kcrctab` 重建 `Module.symvers` 的参考脚本 | 镜像路径按脚本内说明修改 |

`data/config.txt` 中的 P40 关键行：

```text
CONFIG_CC_VERSION_TEXT="Android (7485623, based on r416183b1) clang version 12.0.7 (...c935d99d...)"
CONFIG_KALLSYMS_ALL=y
CONFIG_MODVERSIONS=y
CONFIG_MODULE_SIG_FORCE=y
CONFIG_CFI_CLANG=y
CONFIG_CFI_CLANG_SHADOW=y
CONFIG_LTO_CLANG_FULL=y
CONFIG_HKIP_CFI_HARDEN=y
CONFIG_HW_RTG_SCHED=y
CONFIG_SCHED_STAT_YIELD=y
CONFIG_HW_VIP_THREAD=y
# CONFIG_KPROBES is not set
```

P40 的 `CONFIG_MODULE_SIG_KEY` 指向 `huawei_signing_key.pem`（第 6031 行）。
如果你只是在自己的机器上复现、没有华为私钥，可以把该行改为：

```text
CONFIG_MODULE_SIG_KEY=""
```

否则 kbuild 可能因为找不到签名私钥而失败。最终包的 `ksu.ko` 没有签名标记；
加载链在 `src/src/targets/P40-ELS-AN00/fops.c:2007-2012` 先写
`sig_enforce=0`，加载后再恢复，因此不依赖模块签名。注意：改签名配置会改变
最终 `.ko` 的哈希，不能保证与 `e899...` 完全一致。

### 4.2 P40 与 LIO 源码的关系

P40（ELS-AN00）没有公开的 4.2 内核源码；构建使用：

```text
LIO-AL00 5.10.43 源码
  + data/config.txt（P40 .config）
  + KCFLAGS 补足 LIO 源码没有对应 Kconfig 的华为宏
  + data/Module.symvers（P40 导出 CRC）
  + clang 12.0.7 / r416183b1
```

`wlz-src-current/src/kmod/build_ko42.sh:20` 的默认 KCFLAGS 是：

```text
-DCONFIG_HW_RTG_SCHED=1 -DCONFIG_SCHED_STAT_YIELD=1 \
-DCONFIG_SECURITY_SELINUX_SIDTAB_HASH_BITS=9 -I$FLASK_INC
```

**不要**添加 `-DCONFIG_L3CACHE_PARTITION_CTRL`：P40 的
`CONFIG_L3CACHE_PARTITION_CTRL` 没有开启。`CONFIG_KPROBES` 也没有开启，
所以模块走 `CONFIG_KSU_TRACEPOINT_HOOK=y`，不要打开 kprobe。

### 4.3 准备 P40 输出树

#### 方式 A：从 `data/config.txt` 新建输出树（推荐，便于审计）

```bash
export KSRC="$PWD/kernel-src/Code_Opensource/kernel"
export OUT="$PWD/p40-out"
mkdir -p "$OUT"

cp data/config.txt "$OUT/.config"
# 没有华为签名私钥时才改：
# sed -i 's|^CONFIG_MODULE_SIG_KEY=.*|CONFIG_MODULE_SIG_KEY=""|' "$OUT/.config"

make -C "$KSRC" O="$OUT" ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- \
  LLVM=1 LLVM_IAS=1 CLANG_PREBUILTS_PATH="$PWD/toolchain/" \
  HOSTCC=clang HOSTLD=ld.lld HOSTAR=llvm-ar HOSTNM=llvm-nm \
  olddefconfig

make -C "$KSRC" O="$OUT" ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- \
  LLVM=1 LLVM_IAS=1 CLANG_PREBUILTS_PATH="$PWD/toolchain/" \
  HOSTCC=clang HOSTLD=ld.lld HOSTAR=llvm-ar HOSTNM=llvm-nm \
  syncconfig

make -C "$KSRC" O="$OUT" ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- \
  LLVM=1 LLVM_IAS=1 CLANG_PREBUILTS_PATH="$PWD/toolchain/" \
  HOSTCC=clang HOSTLD=ld.lld HOSTAR=llvm-ar HOSTNM=llvm-nm \
  modules_prepare -j"$(nproc)"

# modules_prepare 可能覆盖/清空 Module.symvers，必须最后再复制 P40 表
cp data/Module.symvers "$OUT/Module.symvers"
```

说明：

- `olddefconfig` 会用 LIO 源码的 Kconfig 规范化 P40 config；LIO 源码没有的
  `CONFIG_HW_RTG_SCHED`/`CONFIG_SCHED_STAT_YIELD` 可能从 `.config` 消失，
  构建模块时必须通过 `KCFLAGS` 补回（见 4.4）。
- `CONFIG_CC_VERSION_TEXT` 必须在 `$OUT/.config` 中出现且与 P40 一致：
  `Android (7485623, based on r416183b1) clang version 12.0.7`。
  若出现 `clang version ... dev`，说明 `CLANG_BIN`/`CLANG_PREBUILTS_PATH`
  指到了错误工具链。
- 必须验证 `$OUT/Module.symvers` 仍是 P40 的 12,565 条 CRC，而不是源码树自动
  生成的空表或其它目标表。

#### 方式 B：直接使用包内 `kernel-out-prepared.tar.gz`

```bash
mkdir -p kernel-build
tar -xzf kernel/kernel-out-prepared.tar.gz -C kernel-build
```

该 `out/.config` 是已按 LIO 源码规范化的构建配置（本包中 SHA-256 为
`68fe107764138ecc6668c21dcf0e11d32bd3bcb4220459bdebdd655b42b103da`），
不等于原始 `data/config.txt` 的逐字节内容：部分 P40 选项不在 LIO Kconfig
中而被 `olddefconfig` 去掉，`KCFLAGS` 负责补宏。其 `out/Module.symvers`
包含同一组 12,565 条 P40 CRC（文件行尾可能带 tab，所以文件哈希与
`data/Module.symvers` 不同）。为避免误用：

```bash
cp data/Module.symvers "$PWD/kernel-build/out/Module.symvers"
```

无论使用哪种方式，最终都以 **4.6 的 CRC 回验** 为准，不以 `.config` 文件
哈希单独判定。

### 4.4 配置必查项

在 `OUT/.config` 和 `OUT/include/generated/autoconf.h` 中确认：

```bash
grep -E '^(CONFIG_CC_VERSION_TEXT|CONFIG_LOCALVERSION|CONFIG_MODULES|CONFIG_MODULE_UNLOAD|CONFIG_MODVERSIONS|CONFIG_CFI_CLANG|CONFIG_CFI_CLANG_SHADOW|CONFIG_HKIP_CFI_HARDEN|CONFIG_LTO_CLANG_FULL|CONFIG_KALLSYMS|CONFIG_KALLSYMS_ALL|CONFIG_HW_RTG_SCHED|CONFIG_SCHED_STAT_YIELD|CONFIG_MODULE_SIG_FORCE)' "$OUT/.config"
grep -E '^# CONFIG_(KPROBES|KRETPROBES|L3CACHE_PARTITION_CTRL|ARM64_PTR_AUTH|DEBUG_SPINLOCK)' "$OUT/.config"
# 若 CONFIG_HW_RTG_SCHED / CONFIG_SCHED_STAT_YIELD 被 LIO Kconfig 去掉，
# autoconf.h 中可能没有；它们由上面的 KCFLAGS -D 在模块编译阶段提供。
```

必须满足：

- `CONFIG_MODVERSIONS=y`；
- `CONFIG_MODULE_SIG_FORCE=y`（加载前 exploit 会临时关掉 `sig_enforce`）；
- `CONFIG_KALLSYMS_ALL=y`；
- `CONFIG_CFI_CLANG=y`、`CONFIG_LTO_CLANG_FULL=y`、
  `CONFIG_HKIP_CFI_HARDEN=y`（P40 目标配置）；
- `CONFIG_LOCALVERSION=""`，vermagic 应为
  `5.10.43 SMP preempt mod_unload modversions aarch64`；
- `# CONFIG_KPROBES is not set`；
- `# CONFIG_L3CACHE_PARTITION_CTRL is not set`；
- `CONFIG_HW_RTG_SCHED` / `CONFIG_SCHED_STAT_YIELD` 若被 Kconfig 去掉，
  以 KCFLAGS 的 `-D` 版本为准，编译命令中不要漏掉它们。

### 4.5 构建模块

目标模块源码在 `wlz-src-current/src/kmod`。使用 `build_ko42.sh` 或手工命令
都可以；由于脚本内部会重新跑 `olddefconfig`/`syncconfig`，**手工命令更容易
保证 P40 `Module.symvers` 在最后生效**。下面是等价的手工步骤：

```bash
export KSRC="$PWD/kernel-src/Code_Opensource/kernel"
export OUT="$PWD/p40-out"
export KSU="$PWD/wlz-src-current/src/kmod"
export CLANG_BIN="$PWD/toolchain/bin"
export FLASK_INC="$PWD/kernel-build/flaskinc"

export KCFLAGS="-DCONFIG_HW_RTG_SCHED=1 -DCONFIG_SCHED_STAT_YIELD=1 \
-DCONFIG_SECURITY_SELINUX_SIDTAB_HASH_BITS=9 -I$FLASK_INC"

# 清理 kmod 旧对象，避免复用不同 config 的 .o
find "$KSU" -maxdepth 3 \
  \( -name '*.o' -o -name '*.cmd' -o -name '*.ko' -o -name '*.mod' \
     -o -name '*.mod.c' -o -name 'Module.symvers' -o -name 'modules.order' \
     -o -name '*.lto.o' \) -delete

make -C "$KSRC" O="$OUT" M="$KSU" KSU_SRC="$KSU" KSU_LOCAL_VERSION=4594 \
  ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- LLVM=1 LLVM_IAS=1 \
  CLANG_PREBUILTS_PATH="$PWD/toolchain/" HOSTCC=clang HOSTLD=ld.lld \
  HOSTAR=llvm-ar HOSTNM=llvm-nm \
  KCFLAGS="$KCFLAGS" \
  CONFIG_KSU=m CONFIG_KSU_TRACEPOINT_HOOK=y CONFIG_KSU_SELINUX_BITMAP=y \
  KBUILD_MODPOST_WARN=1 modules -j8
```

构建脚本 `wlz-src-current/src/kmod/build_ko42.sh:13-51` 做了同样的
`olddefconfig`、`syncconfig`、清理和 `modules`；如果使用脚本，在脚本结束后
必须再次确认 `OUT/Module.symvers` 仍是 P40 表，并在必要时复制
`data/Module.symvers` 后重编，不能只看脚本退出码。

产物：

```text
wlz-src-current/src/kmod/kernelsu.ko
```

### 4.6 构建结果回验

按顺序执行，任何一步不符合都要先修正再加载：

```bash
KO="$PWD/wlz-src-current/src/kmod/kernelsu.ko"

# 1) 模块身份、vermagic、版本串
aarch64-linux-gnu-nm -u "$KO" | wc -l
strings "$KO" | grep -m1 -E 'vermagic=|Android \(7485623'
readelf -SW "$KO" | grep -E '\.text|__versions'

# 2) this_module::init 槽位必须是 0x160
readelf -r "$KO" | grep -i -B1 -A3 'init_module\|this_module' | head -30
```

最终 `bin/ksu/ksu.ko` 的对应结果：

```text
UND 个数                 130（nm -u 去重后）
vermagic                 5.10.43 SMP preempt mod_unload modversions aarch64
__versions              131 项（0x20c0 字节；含 module_layout）
.text 对齐               4096
__cfi_check              .text+0x0，存在
CFI 符号                 66 个 .cfi_jt_* 符号
```

`this_module::init` 偏移是 P40 的 `0x160`。`ksu_loader.c:34-38` 已把
旧模块的 `0x158 -> 0x160` 兼容修正保留；但正确重建时重定位本来就应落在
`0x160`，不要依赖 loader 修正。

### 4.7 P40 `Module.symvers` 与 CRC 回验

`data/Module.symvers` 不是 LIO 源码树生成的表，而是从 P40 镜像的
`__ksymtab`/`__kcrctab` 解析得到：

```text
格式: 0xCRC<TAB>symbol<TAB>vmlinux<TAB>EXPORT_SYMBOL[_GPL]
行数: 12,565
```

`data/gen_symvers.py` 给出提取参考；正常重建时不要用 LIO 源码树生成的空表或
其它目标机的表。最终 `ksu.ko` 的 `__versions` 必须与 P40 表逐项匹配。

核对最终模块的 131 条 CRC：

```bash
aarch64-linux-gnu-objcopy --dump-section __versions=/tmp/ver.bin \
  bin/ksu/ksu.ko /tmp/ksu.ko.copy
# 注意：GNU objcopy 在“只有输入、没有输出文件”时会把输入当作原地输出；
# 上面的 /tmp/ksu.ko.copy 是必要的输出文件，用于保证 bin/ksu/ksu.ko 不被改写。
# 校验完可删除 /tmp/ksu.ko.copy。

python3 - <<'PY'
import struct
b = open('/tmp/ver.bin', 'rb').read()
syms = {}
for line in open('data/Module.symvers'):
    p = line.rstrip('\n').split('\t')
    if len(p) >= 2:
        syms[p[1]] = int(p[0], 16)
ok = bad = missing = 0
for i in range(0, len(b), 64):
    crc = struct.unpack_from('<Q', b, i)[0]
    name = b[i+8:i+64].split(b'\0', 1)[0].decode('latin1')
    if name not in syms:
        missing += 1
    elif syms[name] == crc:
        ok += 1
    else:
        bad += 1
print('entries', len(b)//64, 'crc_ok', ok, 'bad', bad, 'missing', missing)
PY
```

本包最终 `bin/ksu/ksu.ko`（SHA-256 `e8991be5...`）的实际结果：

```text
entries 131 crc_ok 131 bad 0 missing 0
```

同时确认 `.comment`/`CONFIG_CC_VERSION_TEXT` 是
`Android (7485623, based on r416183b1) clang version 12.0.7`。若 CRC 有
`bad`，说明用了错误 `Module.symvers`、错误 config 或错误的 `.o` 复用。

### 4.8 kallsyms 与 P40 导出符号比对

P40 的加载链不是普通的“所有符号都导出”环境：华为内核有大量未
`EXPORT_SYMBOL` 的符号。当前 loader 采用 **mode A**：

- 保留模块真实 `__versions`；
- 对 **导出** import 保持 `SHN_UNDEF`，交给内核做 CRC 校验；
- 只对 **未导出** import 使用 `ksu_syms` 表写 `SHN_ABS = 地址 + slide`。

对应实现：

```text
src/src/targets/P40-ELS-AN00/ksu_loader.c:34-38    this_module init 0x160
src/src/targets/P40-ELS-AN00/ksu_loader.c:40-55    ksu_syms / ksu_exports 查表
src/src/targets/P40-ELS-AN00/ksu_loader.c:243-278  mode A / SHN_ABS 逻辑
src/src/targets/P40-ELS-AN00/ksu_loader.c:275-278  UND/patched/left_und/missing 日志
src/src/targets/P40-ELS-AN00/ksu_syms.h:1-252      244 项 legacy 地址表
src/src/targets/P40-ELS-AN00/ksu_exports.h:1-12572 P40 导出表，KSU_EXPORTS_COUNT=12565
```

核对命令：

```bash
# 模块 UND（唯一名字）
aarch64-linux-gnu-nm -u bin/ksu/ksu.ko \
  | awk '{print $NF}' | sort -u > /tmp/ko_und.txt

# P40 导出符号名字
awk -F'\t' '{print $2}' data/Module.symvers \
  | sort -u > /tmp/p40_exports.txt

# P40 全量 kallsyms 名字（格式：addr type name）
awk '{print $3}' data/kallsyms.txt \
  | sort -u > /tmp/p40_kallsyms.txt

# 未导出的 import
comm -23 /tmp/ko_und.txt /tmp/p40_exports.txt > /tmp/ko_nonexported.txt

# 未导出 import 必须在 P40 kallsyms 中存在
comm -23 /tmp/ko_nonexported.txt /tmp/p40_kallsyms.txt > /tmp/ko_missing.txt

wc -l /tmp/ko_und.txt /tmp/p40_exports.txt \
      /tmp/ko_nonexported.txt /tmp/ko_missing.txt
```

本包最终模块的实际结果：

```text
130 个 UND
130 个全部在 P40 导出表
0 个未导出 import
0 个 kallsyms 缺失
```

因此当前 mode A 的加载日志应类似：

```text
ksu: keep __versions: 0x20c0 bytes (kernel CRC check active)
ksu: UND=130 patched=0 left_und=130 missing=0 mode=kernel-crc
     (table=244 exports=12565 versions=1)
```

- `ksu_syms.h` 的 244 项是 legacy 全集；当前 130 个 UND 都是导出符号，
  所以不靠它补洞，但保留以兼容以后/旧模块的未导出 import；
- 若以后重新编译出**新的未导出 import**，`comm -23` 会给出名字；必须确认
  它在 `data/kallsyms.txt` 有地址，并把这些名字加入 `ksu_syms.h` 后重编
  `ksu_load_run`。否则加载日志会打印 `ksu: UNRESOLVED ...` 并中止；
- 如果当前版本需要重新生成 `ksu_syms.h`，可按
  `ksuBuild_probility/tools/ksu/gen_syms.py` 的思路：用 `nm -u` 取 UND，
  在 `kallsyms.txt` 按第三列取地址，生成 `{"name", 0x...UL}` 数组。
  **注意**：当前源码里的 244 项表是 legacy 表，直接用当前 130 项重建会把表
  缩小；只有明确要放弃旧模块兼容时才覆盖它。

**KASLR 注意**：`data/kallsyms.txt` 是**未加 slide**的 P40 基址表（第一行
`_protect_start`/`_text` 为 `ffffffc010000000`）。loader 会在运行时执行
`st_value = 表中地址 + slide`（`ksu_loader.c:270-271`）。不要把已经带
runtime slide 的 `/proc/kallsyms` 当前地址直接喂给这张表；若只能用 runtime
dump，先按 `slide` 反向减去，再生成表。

### 4.9 可选的严格 ABI/CFI 审计

解压 `kernelsu` 源码后可以运行 WLZ 的审计器：

```bash
awk -F'\t' '{print $2}' data/Module.symvers | sort -u > /tmp/p40_exports.txt
python3 wlz-src-current/tools/verify_ko.py bin/ksu/ksu.ko \
  /tmp/p40_exports.txt \
  --loader-syms src/src/targets/P40-ELS-AN00/ksu_syms.h \
  --kernel-config data/config.txt \
  --kallsyms data/kallsyms.txt \
  --strict-cfi
```

本包最终 `e899...` 的实际结果：

- `[1]`–`[7]` 全部 PASS，最终输出 `ABI checks passed.`；
- `[4]` 显示 `exports=130/130, loader-resolved non-exported=0,
  kallsyms verified=yes`；
- `[7]` 显示目标 config 的 CFI/LTO/MODVERSIONS 姿态与模块匹配：
  `__cfi_check=present @ .text+0x0`、`.cfi_jt symbols=66`、`sections=1`，
  `__versions entries=131`。

注意：如果直接用没有输出文件的 `aarch64-linux-gnu-objcopy --dump-section ...`
处理 `bin/ksu/ksu.ko`，GNU objcopy 会把输入当输出原地改写，导致 `.cfi_jt`
section 丢失、`verify_ko` 的 `[7]` 变成 `sections=0` 而假失败。因此 4.7 的
命令必须带临时输出文件（例如 `/tmp/ksu.ko.copy`），不能修改交付的 `ksu.ko`。

## 5. 用户态/加载器

- `ksu_load_run` 可由本包 `src/` 的 `make ksu_load_run` 重建：
  ```text
  1c01c265637f4d1bae983cbff3862fcc1af1ee6b4fa9b3db520e3f67a42c3283
  ```
- `ksud` wrapper、`ksud.real`（官方 libksud 3.3.2）、`su_fdchan`、`ksuinit`：
  源码/构建入口在 WLZ 归档的 `wlz-src-current/src/userspace` 和
  `wlz-src-current/src/cve_gate_direct` 中；最终可用二进制已放在本包
  `bin/ksu`，运行时由 `root.py` 安装到 `/data/adb`。
- `KernelSU-v3.3.2.apk` 是官方 UAPI7 管理器；`ksud.standalone` 是官方备用
  standalone 入口。重建这些官方组件时需使用对应版本，不能与 UAPI6 混装。

## 6. 构建参数速查

| 变量/参数 | 用途 | 示例 |
|---|---|---|
| `PROJECT` | exploit target | `P40-ELS-AN00` |
| `NDK_ROOT` | Android NDK 根 | `/root/ndk/android-ndk-r29` |
| `NDK_HOST_TAG` | NDK 宿主平台 | `linux-x86_64` |
| `EXP_NOSTATICPIE` | P40 特殊静态 PIE 开关 | `1`（在 Makefile 的 P40 filter 中） |
| `KSRC` | 内核源码树 | `.../Code_Opensource/kernel` |
| `OUT` | 内核输出树 | `.../p40-out` |
| `CLANG_BIN` | clang 12.0.7 bin | `.../toolchain/bin` |
| `FLASK_INC` | SELinux flask 头 | `.../kernel-build/flaskinc` |
| `KSU` | kmod 源码目录 | `.../wlz-src-current/src/kmod` |
| `KSU_LOCAL_VERSION` | 构建脚本内置版本 | 最终脚本为 `4594` |
| `CONFIG_MODULE_SIG_KEY` | 本机无华为私钥时置空 | `""`（会改变最终哈希） |

## 7. 最终产物校验

```text
bin/cve-2026-43499   2,660,544  300b3d1a3837b7c79591fb2d23057caf45faae8e94905969e16c673ddc2ecf8a
bin/cve-exp64        2,157,200  d6d122b96def48f2d6ce0f8f8dd27232d8b4027e72b85b63bd800cfa999cd7f7
bin/hu                  15,632  9a610e38b3b5cad47e0cef81f1324ea3a4c41478aff68a6b019abdc313965c88
bin/ksu/ksu.ko       7,530,968  e8991be590bca1856a39fd3fb6f5fbc086af7d18b76f5576c5f652b2edee5aa5
bin/ksu/ksu_load_run 2,511,792  1c01c265637f4d1bae983cbff3862fcc1af1ee6b4fa9b3db520e3f67a42c3283
bin/ksu/su_fdchan       21,680  97819ad5753cc9d6ab6f142fa970066b4cb1ad459cfb71d63b83a0353bb752aa
```

完整列表见 `bin/SHA256SUMS.txt`；压缩源码/工具归档的哈希见根目录
`SHA256SUMS.txt`。
