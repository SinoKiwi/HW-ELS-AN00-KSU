# kernelsu/ — WLZ KernelSU 源码、工具与文档

## 归档

```text
kernelsu/wlz-kernelsu-source.tar.gz
```

- 归档 SHA-256：
  `71b188a7c031ee8e06fb21232298ff90768fdd9f4fd58d308b71be36705ec8fa`；
- 解压后顶层目录为 `wlz-src-current/`，包含：
  - `src/kmod/`：最终内核模块源码、`build_ko42.sh`、policy_store 等；
  - `src/userspace`、`src/cve_gate_direct/`：用户态、提权载荷和 loader
    相关源码/构建脚本；
  - `tools/`：guard、verify、目标/构建 config 等；
  - `docs/`：使用、移植、HBN 偏差审计、LSPosed/Vector 记录；
  - `release_sdcard/`：设备端一键包资产；
  - `bin/`、`src/kmod/kernelsu.ko` 等已构建产物（源归档内含，便于核对）。

## 使用

```bash
tar -xzf kernelsu/wlz-kernelsu-source.tar.gz -C .
```

构建 `kernelsu.ko` 的入口：

```bash
bash wlz-src-current/src/kmod/build_ko42.sh
```

环境变量和要求见包根 `BUILD.md` 及归档内
`wlz-src-current/README.md:105-127`。

## 命名说明

源码中保留了 WLZ/HBN/LIO 上游标识和目标目录名；这些是编译、符号和 ABI 的一部分，
不能按 P40 的 ELS 命名机械替换。实际在 P40 上运行的 exploit target、`hu` relay
和 Windows 脚本已使用 ELS 命名，具体例外见包根 `TECH.md` 第 10 节。

模块最终产物与包根 `bin/ksu/ksu.ko` 对应：

```text
SHA-256 e8991be590bca1856a39fd3fb6f5fbc086af7d18b76f5576c5f652b2edee5aa5
```
