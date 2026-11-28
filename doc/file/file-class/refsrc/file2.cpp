// file2.cpp — 五层结构的落地实现（package/namespace/class/command/action）
// 与 src/file/file.cpp 的差异集中体现为：
//   1) 动作值是 BITn；命令表驱动，别名同表登记；help 可由表生成
//   2) deal_cmd 返回真实退出码；参数解析集中、缺参立即报错并给 usage
//   3) 所有 I/O 走 fs_core（RAII + 显式错误 + 原子替换），不再有裸 new[]/system()
#include "file2.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <string_view>
#include <system_error>

#include "file2_action.i"
#include "fs_hash.h"
#include "fs_text.h"

namespace n_file2 {
namespace {

namespace fs = std::filesystem;

const char* const kVersion = "0.1.0";

bool parse_u64(const std::string& text, uint64_t* value)
{
    if (text.empty() || value == nullptr) return false;
    errno = 0;
    char* end = nullptr;
    unsigned long long parsed = std::strtoull(text.c_str(), &end, 0);
    if (errno != 0 || end == text.c_str() || *end != '\0') return false;
    *value = (uint64_t)parsed;
    return true;
}

std::string json_escape(const std::string& text)
{
    std::string out;
    out.reserve(text.size() + 8);
    for (char ch : text) {
        switch (ch) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if ((unsigned char)ch < 0x20) {
                char buffer[8];
                std::snprintf(buffer, sizeof(buffer), "\\u%04x", (unsigned char)ch);
                out += buffer;
            } else {
                out.push_back(ch);
            }
        }
    }
    return out;
}

std::string truncate_text(std::string_view text, size_t limit)
{
    if (text.size() <= limit) return std::string(text);
    std::string out(text.substr(0, limit));
    out += "...";
    return out;
}

void hex_dump(std::ostream& out, const std::vector<uint8_t>& data, uint64_t base)
{
    const size_t kPerLine = 16;
    for (size_t i = 0; i < data.size(); i += kPerLine) {
        char address[32];
        std::snprintf(address, sizeof(address), "%08llx  ", (unsigned long long)(base + i));
        out << address;
        for (size_t j = 0; j < kPerLine; ++j) {
            if (i + j < data.size()) {
                char byte[8];
                std::snprintf(byte, sizeof(byte), "%02x ", data[i + j]);
                out << byte;
            } else {
                out << "   ";
            }
        }
        out << " |";
        for (size_t j = 0; j < kPerLine && i + j < data.size(); ++j) {
            unsigned char ch = data[i + j];
            out << ((ch >= 0x20 && ch < 0x7F) ? (char)ch : '.');
        }
        out << "|\n";
    }
}

std::string relative_name(const fs::directory_entry& entry)
{
    return entry.path().filename().u8string();
}

} // namespace

Cfile2::Cfile2() = default;
Cfile2::~Cfile2() = default;

const char* Cfile2::version()
{
    return kVersion;
}

const CommandSpec* Cfile2::find_command(const std::string& name)
{
    for (int i = 0; i < kFileCommandCount; ++i) {
        if (name == kFileCommands[i].name) return &kFileCommands[i];
        if (kFileCommands[i].alias != nullptr && name == kFileCommands[i].alias) return &kFileCommands[i];
    }
    return nullptr;
}

void Cfile2::print_global_help(std::ostream& out) const
{
    out << kGlobalHelp;
    for (int i = 0; i < kFileCommandCount; ++i) {
        out << "  " << kFileCommands[i].usage;
        if (kFileCommands[i].alias != nullptr) out << "   (alias: " << kFileCommands[i].alias << ")";
        out << "\n";
    }
    out << "\noptions:\n"
           "  --offset N        byte offset (base 0/0x allowed)\n"
           "  --length N        byte length\n"
           "  --out FILE        write result to FILE (atomic)\n"
           "  --algo NAME       sha256 | crc32c\n"
           "  --max-edits N     diff edit-distance cap (default 1024)\n"
           "  --hex             hex dump\n"
           "  --json            machine-readable output\n"
           "  -q/--quiet -v/--verbose -n/--dry-run --no-atomic\n"
           "  -h/--help -V/--version\n"
           "\nexit codes: 0 ok, 1 usage, 2 not found, 3 i/o error, 4 different\n";
}

void Cfile2::print_command_help(const CommandSpec& spec, std::ostream& out) const
{
    out << "usage: " << spec.usage << "\n  " << spec.help << "\n";
}

int Cfile2::usage_error(const std::string& message, std::ostream& err) const
{
    err << "error: " << message << "\n";
    err << "hint: run 'file2 --help' for usage\n";
    return kExitUsage;
}

int Cfile2::fail(const Status& status, std::ostream& err) const
{
    err << "error: " << status.to_string() << "\n";
    switch (status.code()) {
    case Err::not_found: return kExitNotFound;
    case Err::invalid_argument: return kExitUsage;
    default: return kExitIo;
    }
}

bool Cfile2::parse_options(const std::vector<std::string>& args, Parsed* parsed, std::string* error)
{
    for (size_t i = 0; i < args.size(); ++i) {
        const std::string& token = args[i];
        if (token == "--") {
            for (size_t j = i + 1; j < args.size(); ++j) parsed->positional.push_back(args[j]);
            break;
        }
        if (token.size() < 2 || token[0] != '-') {
            parsed->positional.push_back(token);
            continue;
        }
        if (token == "-h" || token == "--help") { parsed->help = true; continue; }
        if (token == "-V" || token == "--version") { parsed->version = true; continue; }
        if (token == "-q" || token == "--quiet") { parsed->options.quiet = true; continue; }
        if (token == "-v" || token == "--verbose") { parsed->options.verbose = true; continue; }
        if (token == "-n" || token == "--dry-run") { parsed->options.dry_run = true; continue; }
        if (token == "--json") { parsed->options.json = true; continue; }
        if (token == "--hex") { parsed->options.hex = true; continue; }
        if (token == "--no-atomic") { parsed->options.no_atomic = true; continue; }

        std::string name = token;
        std::string inline_value;
        bool has_inline = false;
        const size_t equal = token.find('=');
        if (equal != std::string::npos) {
            name = token.substr(0, equal);
            inline_value = token.substr(equal + 1);
            has_inline = true;
        }
        auto take_value = [&](std::string* value) -> bool {
            if (has_inline) { *value = inline_value; return true; }
            if (i + 1 >= args.size()) {
                *error = name + " requires a value";
                return false;
            }
            *value = args[++i];
            return true;
        };

        if (name == "--offset") { if (!take_value(&parsed->offset)) return false; continue; }
        if (name == "--length") { if (!take_value(&parsed->length)) return false; continue; }
        if (name == "--out" || name == "-o") { if (!take_value(&parsed->output)) return false; continue; }
        if (name == "--algo") { if (!take_value(&parsed->algo)) return false; continue; }
        if (name == "--max-edits") {
            std::string value;
            if (!take_value(&value)) return false;
            if (!parse_u64(value, &parsed->max_edits) || parsed->max_edits == 0) {
                *error = "--max-edits must be a positive integer";
                return false;
            }
            continue;
        }
        *error = "unknown option: " + token;
        return false;
    }
    return true;
}

int Cfile2::deal_cmd(int argc, char* argv[])
{
    std::vector<std::string> args;
    args.reserve(argc > 0 ? (size_t)(argc - 1) : 0);
    for (int i = 1; i < argc; ++i) args.push_back(argv[i] != nullptr ? argv[i] : "");
    return run(args, std::cout, std::cerr);
}

int Cfile2::run(const std::vector<std::string>& args, std::ostream& out, std::ostream& err)
{
    if (args.empty()) {
        print_global_help(out);
        err << "error: missing command\n";
        return kExitUsage;
    }

    const std::string& head = args[0];
    if (head == "--help" || head == "-h") { print_global_help(out); return kExitOk; }
    if (head == "--version" || head == "-V") { out << "file2 " << kVersion << "\n"; return kExitOk; }

    const CommandSpec* spec = find_command(head);
    if (spec == nullptr) {
        err << "error: unknown command '" << head << "'\n";
        print_global_help(err);
        return kExitUsage;
    }

    Parsed parsed;
    std::string error;
    if (!parse_options(std::vector<std::string>(args.begin() + 1, args.end()), &parsed, &error)) {
        return usage_error(error, err);
    }
    if (parsed.help) { print_command_help(*spec, out); return kExitOk; }
    if (parsed.version) { out << "file2 " << kVersion << "\n"; return kExitOk; }
    return execute(spec->action, parsed, out, err);
}

int Cfile2::execute(FileAction action, const Parsed& parsed, std::ostream& out, std::ostream& err)
{
    const std::vector<std::string>& pos = parsed.positional;

    if (action == FileAction::help) {
        if (pos.empty()) {
            print_global_help(out);
        } else {
            const CommandSpec* target = find_command(pos[0]);
            if (target == nullptr) return usage_error("unknown command '" + pos[0] + "'", err);
            print_command_help(*target, out);
        }
        return kExitOk;
    }
    if (action == FileAction::version) {
        out << "file2 " << kVersion << "\n";
        return kExitOk;
    }

    auto offset_length = [&](uint64_t* offset, uint64_t* length) -> bool {
        *offset = 0;
        *length = ByteRange::kAll;
        if (!parsed.offset.empty() && !parse_u64(parsed.offset, offset)) {
            usage_error("--offset must be a number", err);
            return false;
        }
        if (!parsed.length.empty() && !parse_u64(parsed.length, length)) {
            usage_error("--length must be a number", err);
            return false;
        }
        return true;
    };

    switch (action) {
    case FileAction::read: {
        if (pos.size() != 1) return usage_error("read expects exactly one file", err);
        uint64_t offset = 0, length = 0;
        if (!offset_length(&offset, &length)) return kExitUsage;
        Result<std::string> data = read_text(pos[0], ByteRange::of(offset, length));
        if (!data.ok()) return fail(data.status(), err);
        if (parsed.options.json) {
            out << "{\"file\":\"" << json_escape(pos[0]) << "\",\"bytes\":" << data.value().size();
            Result<std::string> digest = hash_file(pos[0], "sha256");
            if (digest.ok()) out << ",\"sha256\":\"" << digest.value() << "\"";
            out << "}\n";
        } else if (parsed.options.hex) {
            const std::vector<uint8_t> bytes(data.value().begin(), data.value().end());
            hex_dump(out, bytes, offset);
        } else {
            out.write(data.value().data(), (std::streamsize)data.value().size());
        }
        return kExitOk;
    }

    case FileAction::cut: {
        if (pos.size() != 2) return usage_error("cut expects <source> <output>", err);
        uint64_t offset = 0, length = 0;
        if (!offset_length(&offset, &length)) return kExitUsage;
        Result<std::vector<uint8_t>> data = read_all(pos[0], ByteRange::of(offset, length));
        if (!data.ok()) return fail(data.status(), err);
        if (parsed.options.dry_run) {
            out << "dry-run: would write " << data.value().size() << " bytes to " << pos[1] << "\n";
            return kExitOk;
        }
        Status status = write_atomic(pos[1], data.value().data(), data.value().size());
        if (!status.ok()) return fail(status, err);
        if (!parsed.options.quiet) {
            out << "wrote " << data.value().size() << " bytes to " << pos[1] << "\n";
        }
        return kExitOk;
    }

    case FileAction::copy: {
        if (pos.size() != 2) return usage_error("copy expects <source> <destination>", err);
        if (parsed.options.dry_run) {
            Result<uint64_t> size = file_size(pos[0]);
            if (!size.ok()) return fail(size.status(), err);
            out << "dry-run: would copy " << size.value() << " bytes " << pos[0] << " -> " << pos[1] << "\n";
            return kExitOk;
        }
        CopyOptions options;
        options.atomic = !parsed.options.no_atomic;
        options.fsync_data = parsed.options.verbose;
        uint64_t copied = 0;
        Status status = copy_file(pos[0], pos[1], options, &copied);
        if (!status.ok()) return fail(status, err);
        if (!parsed.options.quiet) out << "copied " << copied << " bytes\n";
        return kExitOk;
    }

    case FileAction::create: {
        if (pos.size() != 1) return usage_error("create expects one file", err);
        if (parsed.options.dry_run) {
            out << "dry-run: would create " << pos[0] << "\n";
            return kExitOk;
        }
        Result<FileHandle> handle = FileHandle::open_write(pos[0], true);
        if (!handle.ok()) return fail(handle.status(), err);
        Status status = handle.value().close();
        if (!status.ok()) return fail(status, err);
        return kExitOk;
    }

    case FileAction::remove: {
        if (pos.size() != 1) return usage_error("remove expects one file", err);
        if (parsed.options.dry_run) {
            out << "dry-run: would remove " << pos[0] << "\n";
            return kExitOk;
        }
        std::error_code error;
        bool removed = fs::remove(pos[0], error);
        if (error) return fail(Status::from_system(error.value(), "remove '" + pos[0] + "'"), err);
        if (!removed) return fail(Status(Err::not_found, "remove: no such file: " + pos[0]), err);
        return kExitOk;
    }

    case FileAction::rename: {
        if (pos.size() != 2) return usage_error("rename expects <old> <new>", err);
        if (parsed.options.dry_run) {
            out << "dry-run: would rename " << pos[0] << " -> " << pos[1] << "\n";
            return kExitOk;
        }
        std::error_code error;
        fs::rename(pos[0], pos[1], error);
        if (error) return fail(Status::from_system(error.value(), "rename '" + pos[0] + "'"), err);
        return kExitOk;
    }

    case FileAction::exist: {
        if (pos.size() != 1) return usage_error("exist expects one path", err);
        Result<bool> exists = path_exists(pos[0]);
        if (!exists.ok()) return fail(exists.status(), err);
        if (parsed.options.json) {
            out << "{\"path\":\"" << json_escape(pos[0]) << "\",\"exists\":" << (exists.value() ? "true" : "false")
                << "}\n";
        } else if (!parsed.options.quiet) {
            out << (exists.value() ? "exists" : "missing") << "\n";
        }
        return exists.value() ? kExitOk : kExitNotFound;
    }

    case FileAction::size: {
        if (pos.size() != 1) return usage_error("size expects one file", err);
        Result<uint64_t> size = file_size(pos[0]);
        if (!size.ok()) return fail(size.status(), err);
        if (parsed.options.json) {
            out << "{\"file\":\"" << json_escape(pos[0]) << "\",\"size\":" << size.value() << "}\n";
        } else {
            out << size.value() << "\n";
        }
        return kExitOk;
    }

    case FileAction::hash: {
        if (pos.size() != 1) return usage_error("hash expects one file", err);
        const std::string algorithm = parsed.algo.empty() ? "sha256" : parsed.algo;
        Result<std::string> digest = hash_file(pos[0], algorithm);
        if (!digest.ok()) return fail(digest.status(), err);
        if (parsed.options.json) {
            out << "{\"file\":\"" << json_escape(pos[0]) << "\",\"algo\":\"" << json_escape(algorithm)
                << "\",\"digest\":\"" << digest.value() << "\"}\n";
        } else {
            out << digest.value() << "\n";
        }
        return kExitOk;
    }

    case FileAction::compare: {
        if (pos.size() != 2) return usage_error("compare expects <left> <right>", err);
        Result<bool> same = same_content(pos[0], pos[1]);
        if (!same.ok()) return fail(same.status(), err);
        if (parsed.options.json) {
            out << "{\"left\":\"" << json_escape(pos[0]) << "\",\"right\":\"" << json_escape(pos[1])
                << "\",\"equal\":" << (same.value() ? "true" : "false") << "}\n";
        } else if (!parsed.options.quiet) {
            out << (same.value() ? "equal" : "different") << "\n";
        }
        return same.value() ? kExitOk : kExitDifferent;
    }

    case FileAction::diff: {
        if (pos.size() != 2) return usage_error("diff expects <left> <right>", err);
        Result<std::string> left = read_text(pos[0]);
        if (!left.ok()) return fail(left.status(), err);
        Result<std::string> right = read_text(pos[1]);
        if (!right.ok()) return fail(right.status(), err);

        const std::vector<LineSpan> left_lines = split_lines(left.value());
        const std::vector<LineSpan> right_lines = split_lines(right.value());
        bool exceeded = false;
        const std::vector<DiffOp> ops =
            diff_lines(left_lines, left.value(), right_lines, right.value(), (size_t)parsed.max_edits, &exceeded);

        std::ostringstream body;
        if (exceeded) {
            body << "# diff aborted: edit distance exceeds " << parsed.max_edits << "\n";
        } else if (parsed.options.json) {
            body << "{\"left\":\"" << json_escape(pos[0]) << "\",\"right\":\"" << json_escape(pos[1])
                 << "\",\"equal\":" << count_kind(ops, DiffKind::equal)
                 << ",\"remove\":" << count_kind(ops, DiffKind::remove)
                 << ",\"insert\":" << count_kind(ops, DiffKind::insert) << ",\"ops\":[";
            bool first = true;
            for (const DiffOp& op : ops) {
                if (op.kind == DiffKind::equal) continue;
                if (!first) body << ",";
                first = false;
                body << "{\"op\":\"" << (op.kind == DiffKind::remove ? "-" : "+") << "\",\"left\":"
                     << (op.left_index + 1) << ",\"right\":" << (op.right_index + 1) << ",\"text\":\""
                     << json_escape(truncate_text(op.kind == DiffKind::remove
                                                      ? line_view(left.value(), left_lines[op.left_index])
                                                      : line_view(right.value(), right_lines[op.right_index]),
                                                  240))
                     << "\"}";
            }
            body << "]}\n";
        } else {
            body << "# equal=" << count_kind(ops, DiffKind::equal) << " remove=" << count_kind(ops, DiffKind::remove)
                 << " insert=" << count_kind(ops, DiffKind::insert) << "\n";
            for (const DiffOp& op : ops) {
                if (op.kind == DiffKind::equal) continue;
                if (op.kind == DiffKind::remove) {
                    body << "- " << (op.left_index + 1) << ": "
                         << truncate_text(line_view(left.value(), left_lines[op.left_index]), 240) << "\n";
                } else {
                    body << "+ " << (op.right_index + 1) << ": "
                         << truncate_text(line_view(right.value(), right_lines[op.right_index]), 240) << "\n";
                }
            }
        }

        const std::string text = body.str();
        if (!parsed.output.empty()) {
            Status status = write_atomic(parsed.output, text.data(), text.size());
            if (!status.ok()) return fail(status, err);
        } else {
            out << text;
        }
        if (exceeded) return kExitIo;
        return (count_kind(ops, DiffKind::remove) + count_kind(ops, DiffKind::insert)) == 0 ? kExitOk
                                                                                            : kExitDifferent;
    }

    case FileAction::search: {
        if (pos.size() != 2) return usage_error("search expects <file> <needle>", err);
        if (pos[1].empty()) return usage_error("needle must not be empty", err);
        Result<std::vector<uint8_t>> data = read_all(pos[0]);
        if (!data.ok()) return fail(data.status(), err);
        const std::string_view haystack(reinterpret_cast<const char*>(data.value().data()), data.value().size());
        const std::string_view needle(pos[1]);
        std::vector<size_t> hits;
        size_t from = 0;
        while (hits.size() < 100000) {
            size_t at = find_bytes(haystack, needle, from);
            if (at == std::string_view::npos) break;
            hits.push_back(at);
            from = at + 1;
        }
        if (parsed.options.json) {
            out << "{\"file\":\"" << json_escape(pos[0]) << "\",\"needle\":\"" << json_escape(pos[1])
                << "\",\"count\":" << hits.size() << ",\"offsets\":[";
            for (size_t i = 0; i < hits.size(); ++i) {
                if (i != 0) out << ",";
                out << hits[i];
            }
            out << "]}\n";
        } else if (!parsed.options.quiet) {
            for (size_t offset : hits) out << offset << "\n";
            out << "# " << hits.size() << " match(es)\n";
        }
        return hits.empty() ? kExitNotFound : kExitOk;
    }

    case FileAction::list: {
        const std::string directory = pos.empty() ? std::string(".") : pos[0];
        std::error_code error;
        std::vector<fs::directory_entry> entries;
        for (fs::directory_iterator it(directory, error), end; !error && it != end; it.increment(error)) {
            entries.push_back(*it);
        }
        if (error) return fail(Status::from_system(error.value(), "list '" + directory + "'"), err);
        std::sort(entries.begin(), entries.end(), [](const fs::directory_entry& a, const fs::directory_entry& b) {
            return relative_name(a) < relative_name(b);
        });

        if (parsed.options.json) {
            out << "[";
            bool first = true;
            for (const fs::directory_entry& entry : entries) {
                std::error_code entry_error;
                const bool is_directory = entry.is_directory(entry_error);
                const uint64_t size = is_directory ? 0 : (uint64_t)entry.file_size(entry_error);
                if (!first) out << ",";
                first = false;
                out << "{\"name\":\"" << json_escape(relative_name(entry)) << "\",\"type\":\""
                    << (is_directory ? "dir" : "file") << "\",\"size\":" << size << "}";
            }
            out << "]\n";
        } else {
            for (const fs::directory_entry& entry : entries) {
                std::error_code entry_error;
                const bool is_directory = entry.is_directory(entry_error);
                const uint64_t size = is_directory ? 0 : (uint64_t)entry.file_size(entry_error);
                out << (is_directory ? "d " : "- ") << size << "\t" << relative_name(entry) << "\n";
            }
        }
        return kExitOk;
    }

    case FileAction::merge: {
        if (pos.size() < 2) return usage_error("merge expects <output> <input> [input ...]", err);
        if (parsed.options.dry_run) {
            out << "dry-run: would merge " << (pos.size() - 1) << " file(s) into " << pos[0] << "\n";
            return kExitOk;
        }
        const std::string temp = make_temp_path(pos[0], "merge");
        uint64_t total = 0;
        {
            Result<FileHandle> destination = FileHandle::open_write(temp, true);
            if (!destination.ok()) return fail(destination.status(), err);
            std::vector<uint8_t> buffer((size_t)1 << 20);
            for (size_t i = 1; i < pos.size(); ++i) {
                Result<FileHandle> source = FileHandle::open_read(pos[i]);
                if (!source.ok()) {
                    std::remove(temp.c_str());
                    return fail(source.status(), err);
                }
                for (;;) {
                    Result<size_t> got = source.value().read(buffer.data(), buffer.size());
                    if (!got.ok()) {
                        std::remove(temp.c_str());
                        return fail(got.status(), err);
                    }
                    if (got.value() == 0) break;
                    Status status = destination.value().write_all(buffer.data(), got.value());
                    if (!status.ok()) {
                        std::remove(temp.c_str());
                        return fail(status, err);
                    }
                    total += got.value();
                }
            }
            Status status = destination.value().sync();
            if (status.ok()) status = destination.value().close();
            if (!status.ok()) {
                std::remove(temp.c_str());
                return fail(status, err);
            }
        }
        Status moved = replace_file(temp, pos[0]);
        if (!moved.ok()) {
            std::remove(temp.c_str());
            return fail(moved, err);
        }
        Status synced = sync_directory(path_dirname(pos[0]));
        if (!synced.ok() && parsed.options.verbose) err << "warning: " << synced.to_string() << "\n";
        if (!parsed.options.quiet) out << "merged " << total << " bytes into " << pos[0] << "\n";
        return kExitOk;
    }

    default:
        return usage_error("unhandled action", err);
    }
}

} // namespace n_file2
