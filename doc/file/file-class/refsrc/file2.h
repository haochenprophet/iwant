// file2.h — 五层结构里的 class/command 层（对标 src/file/file.h 的 Cfile）
// package: refsrc/   namespace: n_file2   class: Cfile2   command: deal_cmd   action: kFileCommands
#ifndef FILE2_H
#define FILE2_H

#include <cstdint>
#include <iosfwd>
#include <string>
#include <vector>

#include "file2_action.h"
#include "fs_core.h"

namespace n_file2 {

class Cfile2 {
public:
    enum ExitCode {
        kExitOk = 0,        // 成功
        kExitUsage = 1,     // 用法/参数错误
        kExitNotFound = 2,  // 目标不存在
        kExitIo = 3,        // I/O 或系统错误
        kExitDifferent = 4, // 比较结果为不同
    };

    Cfile2();
    ~Cfile2();

    // CLI 入口：返回进程退出码（不再"恒返回 0"）。
    int deal_cmd(int argc, char* argv[]);

    // 可测试入口：不依赖全局 argv / stdio。
    int run(const std::vector<std::string>& args, std::ostream& out, std::ostream& err);

    static const char* version();

private:
    struct Options {
        bool quiet{false};
        bool verbose{false};
        bool json{false};
        bool dry_run{false};
        bool no_atomic{false};
        bool hex{false};
    };

    struct Parsed {
        Options options;
        std::vector<std::string> positional;
        std::string offset;
        std::string length;
        std::string output;
        std::string algo;
        uint64_t max_edits{1024};
        bool help{false};
        bool version{false};
    };

    static bool parse_options(const std::vector<std::string>& args, Parsed* parsed, std::string* error);
    static const CommandSpec* find_command(const std::string& name);

    int execute(FileAction action, const Parsed& parsed, std::ostream& out, std::ostream& err);
    int fail(const Status& status, std::ostream& err) const;
    int usage_error(const std::string& message, std::ostream& err) const;

    void print_global_help(std::ostream& out) const;
    void print_command_help(const CommandSpec& spec, std::ostream& out) const;
};

} // namespace n_file2

#endif // FILE2_H
