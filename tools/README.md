# tools/ — 难以获取的工具

## 已放入

### clang r416183b1 工具链（Github请从Release下载）

```text
tools/linux-x86-refs_heads_android12-release-clang-r416183b1.tar.gz
```

- 内容：Linux x86_64 宿主 clang 12.0.7 / Huawei `Android (7485623, based on
  r416183b1)` 工具链；
- 用途：构建 `wlz-kernelsu-source.tar.gz` 中的 `src/kmod` 内核模块；
- 解压：

```bash
mkdir -p toolchain
tar -xzf tools/linux-x86-refs_heads_android12-release-clang-r416183b1.tar.gz -C toolchain
export CLANG_BIN="$PWD/toolchain/bin"
```

归档 SHA-256：`3fba6d900e8c4de778939ad79f3421f7357e0f57c2cf8c7552dce3fa68a52ec9`。

该版本不能随意替换为 apt 的 clang；目标内核模块的 `CONFIG_CC_VERSION_TEXT`
和 build 串必须与固件一致。

## 未放入（容易安装/下载，只需记录）

- Android NDK **r29**：用于重编 exploit；放在任意路径，构建时设置
  `NDK_ROOT`；
- Android platform-tools / `adb`；
- Python 3；
- Ubuntu/WSL2 下的常规构建包：
  `make gcc flex bison bc libssl-dev libelf-dev`；
- 可选 `binutils-aarch64-linux-gnu`；
- KernelSU/UAPI7 管理器 APK 已放在 `bin/ksu/`，无需另外下载；
- Vector/ZygiskNext/LSPosed 是本包之外的第三方可选模块，不放入 `tools/`。

## 包内内核构建输入

`kernel/flaskinc.tar.gz` 和 `kernel/kernel-out-prepared.tar.gz` 是内核模块的
构建输入而非通用工具，放在 `kernel/`，说明见 `kernel/README.md`。
