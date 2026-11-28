// file2_action.i — 命令动作表（单 TU 包含；对应 src/file/file_action.i 的角色）
// 与 Cfile 的差异：值域是 BITn；一行一命令；usage/help 必填；别名同表登记。
#ifndef FILE2_ACTION_I
#define FILE2_ACTION_I

#include "file2_action.h"

namespace n_file2 {

static const char* kGlobalHelp =
    "usage: file2 <command> [options] [args]\n"
    "       file2 --help | --version\n"
    "\n"
    "commands:\n";

// 定义（extern 显式声明以获得外部链接，供同 TU 与头文件声明对应）
extern const CommandSpec kFileCommands[] = {
    {"read", "cat", FileAction::read,
     "read <file> [--offset N] [--length N] [--hex] [--json]",
     "write file content to stdout"},
    {"cut", nullptr, FileAction::cut, "cut <source> <output> [--offset N] [--length N]",
     "copy a byte range into a new file (atomic)"},
    {"copy", "cp", FileAction::copy, "copy <source> <destination> [--no-atomic]",
     "copy a file (atomic replace by default)"},
    {"create", "touch", FileAction::create, "create <file>", "create or truncate an empty file"},
    {"remove", "rm", FileAction::remove, "remove <file>", "delete one file"},
    {"delete", "del", FileAction::remove, "delete <file>", "alias of remove"},
    {"rename", "mv", FileAction::rename, "rename <old> <new>", "rename or move a file"},
    {"exist", "ex", FileAction::exist, "exist <path>", "exit 0 when the path exists, 1 otherwise"},
    {"size", "sz", FileAction::size, "size <file> [--json]", "print byte size"},
    {"hash", "digest", FileAction::hash, "hash <file> [--algo sha256|crc32c] [--json]",
     "streaming checksum (default sha256)"},
    {"compare", "fc", FileAction::compare, "compare <left> <right> [--json]",
     "compare content; exit 4 when different"},
    {"diff", "different", FileAction::diff, "diff <left> <right> [--max-edits N] [--out FILE] [--json]",
     "line diff (Myers O(ND))"},
    {"search", "find", FileAction::search, "search <file> <needle> [--json]",
     "find byte pattern occurrences"},
    {"list", "ls", FileAction::list, "list [directory] [--json]", "list directory entries"},
    {"merge", nullptr, FileAction::merge, "merge <output> <input> [input ...]",
     "concatenate inputs atomically (no shell)"},
    {"help", nullptr, FileAction::help, "help [command]", "show help"},
    {"version", nullptr, FileAction::version, "version", "show version"},
};

extern const int kFileCommandCount = (int)(sizeof(kFileCommands) / sizeof(kFileCommands[0]));

} // namespace n_file2

#endif // FILE2_ACTION_I
