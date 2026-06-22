# KPatcher

把可重定位 ELF（`.o`）修补成可加载 Linux 内核模块（`.ko`）的 host 端工具。

普通 `.o` 不带内核模块需要的元数据段，`insmod` 会拒绝加载。KPatcher 在 `.o` 上补齐这些段，产出一份**模板 `.ko`**，上机后再由 `fixup_ko` 用真机的 vermagic / `struct module` 布局 / `module_layout` CRC 完成最终修补。

```
loader_merged.o (普通 ET_REL)
   ↓ KPatcher：LIEF 解析 → ElfConverter 分析 → KoWriter 写出
   ↓   补 .modinfo / __versions / .gnu.linkonce.this_module
   ↓   补 .plt / .init.plt / .text.ftrace_trampoline (SHT_NOBITS)
   ↓   注入 init_module / cleanup_module 重定位
loader.ko (内核认可的模块模板)
   ↓ fixup_ko (在 Android 真机上)
最终可加载的 .ko
```

> 本仓库只包含 KPatcher 本身。模板工程（`.o` 的构建）和 `fixup_ko` 在配套的模板仓库里。

## 依赖

- **CMake ≥ 3.10**
- **C++20** 编译器（MSVC / GCC / Clang 均可）
- **[LIEF](https://github.com/lief-project/LIEF)**（Apache-2.0），需预先构建并安装

### 构建 LIEF

KPatcher 通过 `find_package(LIEF)` 接入**已安装**的 LIEF，所以要先 build + install：

```bash
git clone https://github.com/lief-project/LIEF.git
cd LIEF && mkdir build && cd build

cmake .. \
  -DLIEF_ELF=ON -DLIEF_PE=OFF -DLIEF_MACHO=OFF -DLIEF_DEX=OFF \
  -DLIEF_EXAMPLES=OFF -DLIEF_TESTS=OFF -DLIEF_PYTHON_API=OFF \
  -DLIEF_C_API=OFF -DLIEF_COFF=OFF -DBUILD_SHARED_LIBS=OFF \
  -DLIEF_INSTALL=ON

cmake --build . --config Release
```

安装：

- **Linux/macOS**：`sudo cmake --install .`（默认装到 `/usr` 或 `/usr/local`，`find_package` 自动发现）
- **Windows (MSVC)**：建议指定前缀，方便后面用 `LIEF_DIR` 指向：
  ```bash
  cmake --install . --config Release --prefix C:/LIEF
  ```

## 构建 KPatcher

```bash
git clone <本仓库>
cd KPatcher && mkdir build && cd build

# LIEF 装在默认路径时无需额外参数；否则用 LIEF_DIR 指向 LIEFConfig.cmake 所在目录
cmake .. -DLIEF_DIR=C:/LIEF/lib/cmake/LIEF
cmake --build . --config Release
```

Visual Studio 用户：直接用 VS 打开本目录（VS 内置 CMake），在 `CMakePresets.json` 或 `CMakeSettings.json` 里设置 `LIEF_DIR` 缓存变量即可。

## 用法

```
Usage: KPatcher [options] <input.o> -o <output.ko>

Options:
  -o, --output <path>    Output .ko file path (required)
  -s, --script <path>    Output fixup script path (default: fixup_ko.c)
  -n, --name <name>      Module name (default: derived from input filename)
  -l, --license <lic>    Module license (default: GPL)
  -N, --import-ns <ns>   Add namespace import (repeatable)
  -w, --allowlist <file> Allowlist file (one symbol per line, # for comments)
  -v, --verbose          Verbose output
  -h, --help             Display this help message

Example:
  KPatcher loader_merged.o -o loader.ko -n mymod -w allowed.txt -v
```

## 协议

本项目（KPatcher）基于 **GNU General Public License v2** 开源，详见 [LICENSE](LICENSE)。

依赖 **LIEF**（Apache License 2.0），见
<https://github.com/lief-project/LIEF/blob/main/LICENSE>。

依据 Apache-2.0 的要求：再分发本项目的构建产物或包含 LIEF 时，须保留 LIEF 的版权声明与许可证文本。
