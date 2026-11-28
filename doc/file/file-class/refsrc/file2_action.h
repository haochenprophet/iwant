// file2_action.h — 动作枚举（全部 BITn，修复 src/file/file_action.h 的顺序值问题）
#ifndef FILE2_ACTION_H
#define FILE2_ACTION_H

#include <cstddef>
#include <cstdint>

namespace n_file2 {

// 64 位掩码：每个动作独占一位，可用 & | 组合（Object::is_action 的 bit_and 语义可用）。
enum class FileAction : uint64_t {
    none    = 0,
    read    = 1ull << 0,
    cut     = 1ull << 1,
    copy    = 1ull << 2,
    create  = 1ull << 3,
    remove  = 1ull << 4,
    rename  = 1ull << 5,
    exist   = 1ull << 6,
    size    = 1ull << 7,
    hash    = 1ull << 8,
    compare = 1ull << 9,
    diff    = 1ull << 10,
    search  = 1ull << 11,
    list    = 1ull << 12,
    merge   = 1ull << 13,
    help    = 1ull << 14,
    version = 1ull << 15,
};

struct CommandSpec {
    const char* name;   // 主命令词
    const char* alias;  // 别名（nullptr 表示没有）
    FileAction action;  // 行为
    const char* usage;  // 语法
    const char* help;   // 一行说明
};

extern const CommandSpec kFileCommands[];
extern const int kFileCommandCount;

} // namespace n_file2

#endif // FILE2_ACTION_H
