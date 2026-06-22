# CMakeLists.txt: KPatcher —— 把可重定位 ELF (.o) 修补成可加载内核模块 (.ko) 的 host 工具
#
# KPatcher 运行在开发机（host）上，不在 Android 上。
# 依赖 LIEF（Apache-2.0），需预先构建并安装，详见 README.md。
#
cmake_minimum_required(VERSION 3.10)

# 如果支持，请为 MSVC 编译器启用热重载。
if(POLICY CMP0141)
  cmake_policy(SET CMP0141 NEW)
  set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<IF:$<AND:$<C_COMPILER_ID:MSVC>,$<CXX_COMPILER_ID:MSVC>>,$<$<CONFIG:Debug,RelWithDebInfo>:EditAndContinue>,$<$<CONFIG:Debug,RelWithDebInfo>:ProgramDatabase>>")
endif()

project("KPatcher" LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---- LIEF 依赖（外部构建并安装）----
# 用户需先 build + install LIEF（见 README.md 的"依赖"章节）。
# 若 LIEF 未安装到默认搜索路径，可通过 -DLIEF_DIR=/path/to/LIEFConfig.cmake 指定。
find_package(LIEF REQUIRED COMPONENTS STATIC)

# ---- 可执行文件 ----
add_executable(KPatcher
  src/main.cpp
  src/KPatcher.cpp
  src/ElfConverter.cpp
  src/KoWriter.cpp)

target_include_directories(KPatcher PRIVATE src)

# getopt.h（mingw-w64 移植版）含大量 C 风格 char* = "字面量" 写法，
# 关闭 MSVC 的 /Zc:strictStrings 让它在 C++ 编译单元下通过。
if(MSVC)
  target_compile_options(KPatcher PRIVATE /Zc:strictStrings-)
endif()

target_link_libraries(KPatcher PRIVATE LIEF::LIEF)

find_package(Threads REQUIRED)
target_link_libraries(KPatcher PRIVATE Threads::Threads)

# TODO: 如有需要，请添加测试并安装目标。
