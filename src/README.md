# P40-ELS Exploit Source

本目录是 **P40P-ELS-AN00-Full** 的最终 exploit 源码，只保留实际用于 P40 的 target：

```text
src/src/targets/P40-ELS-AN00/
```

上游算法框架来自 IonStack-HW（CVE-2026-43499 futex PI / configfs 任意读写），
本机适配与后续功能（KSU loader、HU relay、rootsvc、checkroot_ref 清零、
POST_INS_ROUTE、power/ELF/权限修复）综合在 P40 target 与本目录中。参考来源和
具体代码行见包根目录 `README.md` 与 `TECH.md`。

## 构建

```sh
cd src
make PROJECT=P40-ELS-AN00 NDK_ROOT=/path/to/android-ndk-r29 \
  NDK_HOST_TAG=linux-x86_64 EXP_NOSTATICPIE=1 preload hu
```

默认 `PROJECT` 已是 `P40-ELS-AN00`，可省略。产物位于
`src/build/P40-ELS-AN00/bin/`；最终版二进制已放在包根 `bin/`。

## 目录

```text
src/
  Makefile
  src/                     共享代码 + P40-ELS-AN00 target
    vmemmap.c              vmemmap 支持（ELS 命名）
    targets/P40-ELS-AN00/   target.h / fops.c / relay.c / ... / exp64/
```

除 `targets/P40-ELS-AN00` 外不包含其他机型 target；内核源码和 WLZ KernelSU 编译树
单独位于包根 `kernel/`、`kernelsu/`。
