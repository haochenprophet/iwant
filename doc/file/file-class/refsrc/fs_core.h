// fs_core.h — file-class 优化参考实现（核心层）
// 对标 src/file/file.cpp 的 Cfile::f_read/f_write/cut/copy/compare，
// 目标：RAII 句柄、显式错误类型、64 位尺寸、短读/短写循环、原子替换。
// C++17；Windows(Win32 API) 与 POSIX(open/pread/fsync) 双实现。
#pragma once

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace n_file2 {

// ---------------------------------------------------------------- 错误

enum class Err : int {
    ok = 0,
    not_found,        // ENOENT
    permission,       // EACCES / EPERM
    io_error,         // 其余系统错误
    invalid_argument, // 调用方参数错误（不是系统错误）
    unsupported,      // 平台不支持
    no_space,         // ENOSPC
    already_exists,   // EEXIST
    not_regular,      // 不是普通文件（目录/设备/管道）
    interrupted,      // EINTR 重试用尽
    too_large,        // 超出实现上限
};

class Status {
public:
    Status() noexcept = default;
    Status(Err code, std::string message, int system_code = 0)
        : code_(code), message_(std::move(message)), system_code_(system_code) {}

    static Status success() noexcept { return Status(); }
    static Status from_system(int system_code, std::string what); // 映射 errno / GetLastError

    bool ok() const noexcept { return code_ == Err::ok; }
    Err code() const noexcept { return code_; }
    const std::string& message() const noexcept { return message_; }
    int system_code() const noexcept { return system_code_; }
    std::string to_string() const; // "io_error: open 'x': errno=13 (Permission denied)"

private:
    Err code_{Err::ok};
    std::string message_;
    int system_code_{0};
};

template <class T>
class Result {
public:
    Result(T value) : has_(true), value_(std::move(value)) {}      // NOLINT(google-explicit-constructor)
    Result(Status status) : has_(false), status_(std::move(status)) {} // NOLINT
    bool ok() const noexcept { return has_; }
    explicit operator bool() const noexcept { return has_; }
    T& value() noexcept { return value_; }
    const T& value() const noexcept { return value_; }
    T take() noexcept { return std::move(value_); }
    const Status& status() const noexcept { return status_; }

private:
    bool has_;
    T value_{};
    Status status_{};
};

// ---------------------------------------------------------------- 区间

struct ByteRange {
    uint64_t offset{0};
    uint64_t length{0}; // 0 表示空；kAll 表示到文件末尾
    static constexpr uint64_t kAll = ~static_cast<uint64_t>(0);
    static ByteRange all() noexcept { return ByteRange{0, kAll}; }
    static ByteRange of(uint64_t off, uint64_t len) noexcept { return ByteRange{off, len}; }
    bool to_end() const noexcept { return length == kAll; }
};

// 把 [offset, offset+length) 裁剪到 [0, size) 内；返回是否还有内容。
bool clamp_range(ByteRange in, uint64_t size, ByteRange* out) noexcept;

// ---------------------------------------------------------------- 句柄

class FileHandle {
public:
    FileHandle() noexcept = default;
    ~FileHandle();
    FileHandle(FileHandle&& other) noexcept;
    FileHandle& operator=(FileHandle&& other) noexcept;
    FileHandle(const FileHandle&) = delete;
    FileHandle& operator=(const FileHandle&) = delete;

    static Result<FileHandle> open_read(const std::string& path);
    static Result<FileHandle> open_write(const std::string& path, bool truncate);
    static Result<FileHandle> create_new(const std::string& path); // O_CREAT|O_EXCL / CREATE_NEW

    bool valid() const noexcept { return is_valid(); }
    Status close();

    // 从绝对偏移读；内部循环处理短读与 EINTR。返回实际读到的字节数（0 = EOF）。
    Result<size_t> read_at(uint64_t offset, void* buffer, size_t length) const;
    // 顺序读（首次调用时从偏移 0 开始），用于流式场景。
    Result<size_t> read(void* buffer, size_t length);

    Status write_all(const void* data, size_t length);              // 顺序写
    Status write_at(uint64_t offset, const void* data, size_t length); // 绝对位置写
    Status truncate(uint64_t size);
    Status sync(); // fsync / FlushFileBuffers

    Result<uint64_t> size() const;
    intptr_t native() const noexcept; // POSIX: fd，Windows: HANDLE

private:
    bool is_valid() const noexcept;
#ifdef _WIN32
    void* handle_{nullptr}; // HANDLE
#else
    int fd_{-1};
#endif
    uint64_t read_pos_{0};
};

// ---------------------------------------------------------------- 元数据

struct FileInfo {
    uint64_t size{0};
    bool is_regular{false};
    bool is_directory{false};
    bool is_symlink{false};
    uint64_t mtime_ns{0};
};

Result<FileInfo> file_info(const std::string& path);     // 跟随符号链接（stat）
Result<FileInfo> link_info(const std::string& path);     // 不跟随（lstat）
Result<bool> path_exists(const std::string& path);       // 不区分"不存在"与"无权限"是不对的，但 CLI 需要三态

// ---------------------------------------------------------------- 文件操作

Result<uint64_t> file_size(const std::string& path);

// 读整个文件（或区间）。max_bytes 防止误读超大文件；超限返回 too_large。
Result<std::vector<uint8_t>> read_all(const std::string& path, ByteRange range = ByteRange::all(),
                                      uint64_t max_bytes = (uint64_t)1 << 34);
Result<std::string> read_text(const std::string& path, ByteRange range = ByteRange::all(),
                              uint64_t max_bytes = (uint64_t)1 << 32);

// 直接覆盖写（非原子）。
Status write_file(const std::string& path, const void* data, size_t length, bool truncate = true);

struct AtomicOptions {
    bool fsync_data{true};  // 落盘数据
    bool fsync_dir{true};   // 落盘目录项（POSIX；Windows 依赖 MOVEFILE_WRITE_THROUGH）
    bool keep_temp_on_error{false};
};

// 原子替换：同目录临时文件 -> 写入 -> fsync -> rename -> fsync(dir)。失败不留半成品。
Status write_atomic(const std::string& path, const void* data, size_t length,
                    const AtomicOptions& options = AtomicOptions{});

struct CopyOptions {
    bool atomic{true};   // 目标用临时文件+rename
    bool fsync_data{false};
    uint64_t buffer_size{1u << 20};
};

Status copy_file(const std::string& from, const std::string& to, const CopyOptions& options = CopyOptions{},
                 uint64_t* copied_bytes = nullptr);

// 块级比较：先比尺寸，再按 buffer_size 分块 memcmp。返回 true = 内容相同。
Result<bool> same_content(const std::string& left, const std::string& right,
                          uint64_t buffer_size = 1u << 20);

// POSIX: fsync(dir)；Windows: 无操作（MoveFileExW + WRITE_THROUGH 已保证）。
Status sync_directory(const std::string& directory_path);

// 用已写好的临时文件原子替换目标（temp 必须与 target 同目录/同卷）。
Status replace_file(const std::string& temp_path, const std::string& target_path);

// 生成同目录下的临时文件名（不创建文件）。
std::string make_temp_path(const std::string& target_path, const char* tag = "tmp");

std::string path_join(const std::string& directory, const std::string& name);
std::string path_dirname(const std::string& path);
std::string path_basename(const std::string& path);

} // namespace n_file2
