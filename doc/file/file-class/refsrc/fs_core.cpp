// fs_core.cpp — 核心层实现（Windows Win32 / POSIX 双分支）
#include "fs_core.h"

#include <atomic>
#include <cerrno>
#include <cstdio>
#include <cstring>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#else
#  include <fcntl.h>
#  include <sys/stat.h>
#  include <sys/types.h>
#  include <unistd.h>
#endif

namespace n_file2 {
namespace {

constexpr size_t kMaxIoChunk = (size_t)1 << 30; // 单次系统调用上限，避免 size_t 截断

std::string format_system(int code, const std::string& what)
{
#ifdef _WIN32
    char buffer[256] = {0};
    DWORD n = FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr,
                             (DWORD)code, 0, buffer, (DWORD)sizeof(buffer), nullptr);
    std::string text = n ? std::string(buffer, n) : std::string("unknown error");
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' ')) text.pop_back();
    char prefix[64];
    std::snprintf(prefix, sizeof(prefix), "win32=%d", code);
    return what + ": " + prefix + " (" + text + ")";
#else
    char prefix[64];
    std::snprintf(prefix, sizeof(prefix), "errno=%d", code);
    return what + ": " + prefix + " (" + std::strerror(code) + ")";
#endif
}

Err classify_system(int code)
{
#ifdef _WIN32
    switch (code) {
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND:
    case ERROR_INVALID_DRIVE:
        return Err::not_found;
    case ERROR_ACCESS_DENIED:
    case ERROR_SHARING_VIOLATION:
    case ERROR_LOCK_VIOLATION:
        return Err::permission;
    case ERROR_FILE_EXISTS:
    case ERROR_ALREADY_EXISTS:
        return Err::already_exists;
    case ERROR_DISK_FULL:
    case ERROR_HANDLE_DISK_FULL:
        return Err::no_space;
    case ERROR_NOT_ENOUGH_MEMORY:
    case ERROR_OUTOFMEMORY:
        return Err::io_error;
    default:
        return Err::io_error;
    }
#else
    switch (code) {
    case ENOENT:
    case ENOTDIR:
        return Err::not_found;
    case EACCES:
    case EPERM:
    case EROFS:
        return Err::permission;
    case EEXIST:
        return Err::already_exists;
    case ENOSPC:
    case EDQUOT:
        return Err::no_space;
    case EINTR:
        return Err::interrupted;
    case EINVAL:
        return Err::invalid_argument;
    case EISDIR:
        return Err::not_regular;
    default:
        return Err::io_error;
    }
#endif
}

#ifdef _WIN32
std::wstring widen(const std::string& utf8)
{
    if (utf8.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), (int)utf8.size(), nullptr, 0);
    UINT code_page = CP_UTF8;
    DWORD flags = MB_ERR_INVALID_CHARS;
    if (n <= 0) { // 退回系统 ANSI 代码页，保证旧路径可用
        code_page = CP_ACP;
        flags = 0;
        n = MultiByteToWideChar(code_page, flags, utf8.data(), (int)utf8.size(), nullptr, 0);
    }
    if (n <= 0) return std::wstring();
    std::wstring out((size_t)n, L'\0');
    MultiByteToWideChar(code_page, flags, utf8.data(), (int)utf8.size(), &out[0], n);
    return out;
}

Status last_error(const std::string& what)
{
    return Status::from_system((int)::GetLastError(), what);
}
#else
Status last_error(const std::string& what)
{
    return Status::from_system(errno, what);
}
#endif

// 把已写好的临时文件原子替换到目标（不含 fsync 与清理）。
Status write_atomic_rename(const std::string& temp, const std::string& target)
{
#ifdef _WIN32
    std::wstring wide_temp = widen(temp);
    std::wstring wide_target = widen(target);
    if (!::MoveFileExW(wide_temp.c_str(), wide_target.c_str(),
                       MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        return last_error("MoveFileExW '" + target + "'");
    }
#else
    if (::rename(temp.c_str(), target.c_str()) != 0) {
        return last_error("rename '" + target + "'");
    }
#endif
    return Status::success();
}

} // namespace

// ---------------------------------------------------------------- Status

Status Status::from_system(int system_code, std::string what)
{
    if (system_code == 0) return Status(Err::ok, std::move(what));
    return Status(classify_system(system_code), format_system(system_code, what), system_code);
}

std::string Status::to_string() const
{
    if (ok()) return "ok";
    if (system_code_ == 0) return message_;
    return message_;
}

bool clamp_range(ByteRange in, uint64_t size, ByteRange* out) noexcept
{
    if (out == nullptr) return false;
    if (in.offset >= size) { *out = ByteRange{size, 0}; return false; }
    uint64_t available = size - in.offset;
    uint64_t length = in.to_end() ? available : in.length;
    if (length > available) length = available;
    *out = ByteRange{in.offset, length};
    return length > 0;
}

// ---------------------------------------------------------------- FileHandle

FileHandle::~FileHandle()
{
    close();
}

FileHandle::FileHandle(FileHandle&& other) noexcept
{
#ifdef _WIN32
    handle_ = other.handle_;
    other.handle_ = nullptr;
#else
    fd_ = other.fd_;
    other.fd_ = -1;
#endif
    read_pos_ = other.read_pos_;
    other.read_pos_ = 0;
}

FileHandle& FileHandle::operator=(FileHandle&& other) noexcept
{
    if (this != &other) {
        close();
#ifdef _WIN32
        handle_ = other.handle_;
        other.handle_ = nullptr;
#else
        fd_ = other.fd_;
        other.fd_ = -1;
#endif
        read_pos_ = other.read_pos_;
        other.read_pos_ = 0;
    }
    return *this;
}

bool FileHandle::is_valid() const noexcept
{
#ifdef _WIN32
    return handle_ != nullptr && handle_ != INVALID_HANDLE_VALUE;
#else
    return fd_ >= 0;
#endif
}

Status FileHandle::close()
{
    if (!is_valid()) return Status::success();
#ifdef _WIN32
    HANDLE h = (HANDLE)handle_;
    handle_ = nullptr;
    if (!::CloseHandle(h)) return Status::from_system((int)::GetLastError(), "CloseHandle");
#else
    int fd = fd_;
    fd_ = -1;
    if (::close(fd) != 0) return Status::from_system(errno, "close");
#endif
    return Status::success();
}

Result<FileHandle> FileHandle::open_read(const std::string& path)
{
    FileHandle file;
#ifdef _WIN32
    std::wstring wide = widen(path);
    HANDLE h = ::CreateFileW(wide.c_str(), GENERIC_READ,
                             FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                             FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (h == INVALID_HANDLE_VALUE) return last_error("open_read '" + path + "'");
    file.handle_ = h;
#else
    int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) return last_error("open_read '" + path + "'");
    file.fd_ = fd;
#endif
    file.read_pos_ = 0;
    return file;
}

Result<FileHandle> FileHandle::open_write(const std::string& path, bool truncate)
{
    FileHandle file;
#ifdef _WIN32
    std::wstring wide = widen(path);
    HANDLE h = ::CreateFileW(wide.c_str(), GENERIC_WRITE,
                             FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                             truncate ? CREATE_ALWAYS : OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return last_error("open_write '" + path + "'");
    file.handle_ = h;
#else
    int flags = O_WRONLY | O_CREAT | O_CLOEXEC;
    flags |= truncate ? O_TRUNC : 0;
    int fd = ::open(path.c_str(), flags, 0644);
    if (fd < 0) return last_error("open_write '" + path + "'");
    file.fd_ = fd;
#endif
    return file;
}

Result<FileHandle> FileHandle::create_new(const std::string& path)
{
    FileHandle file;
#ifdef _WIN32
    std::wstring wide = widen(path);
    HANDLE h = ::CreateFileW(wide.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return last_error("create_new '" + path + "'");
    file.handle_ = h;
#else
    int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0644);
    if (fd < 0) return last_error("create_new '" + path + "'");
    file.fd_ = fd;
#endif
    return file;
}

Result<size_t> FileHandle::read_at(uint64_t offset, void* buffer, size_t length) const
{
    if (!is_valid()) return Status(Err::invalid_argument, "read_at: invalid handle");
    if (buffer == nullptr && length != 0) return Status(Err::invalid_argument, "read_at: null buffer");
    size_t total = 0;
    uint8_t* out = static_cast<uint8_t*>(buffer);
    while (total < length) {
        size_t chunk = length - total;
        if (chunk > kMaxIoChunk) chunk = kMaxIoChunk;
#ifdef _WIN32
        OVERLAPPED ov;
        std::memset(&ov, 0, sizeof(ov));
        uint64_t pos = offset + total;
        ov.Offset = (DWORD)(pos & 0xFFFFFFFFu);
        ov.OffsetHigh = (DWORD)(pos >> 32);
        DWORD got = 0;
        if (!::ReadFile((HANDLE)handle_, out + total, (DWORD)chunk, &got, &ov)) {
            DWORD e = ::GetLastError();
            if (e == ERROR_HANDLE_EOF) break;
            return Status::from_system((int)e, "ReadFile");
        }
        if (got == 0) break; // EOF
        total += (size_t)got;
#else
        ssize_t got = ::pread(fd_, out + total, chunk, (off_t)(offset + total));
        if (got < 0) {
            if (errno == EINTR) continue;
            return last_error("pread");
        }
        if (got == 0) break; // EOF
        total += (size_t)got;
#endif
    }
    return total;
}

Result<size_t> FileHandle::read(void* buffer, size_t length)
{
    Result<size_t> got = read_at(read_pos_, buffer, length);
    if (got.ok()) read_pos_ += got.value();
    return got;
}

Status FileHandle::write_at(uint64_t offset, const void* data, size_t length)
{
    if (!is_valid()) return Status(Err::invalid_argument, "write_at: invalid handle");
    const uint8_t* in = static_cast<const uint8_t*>(data);
    size_t total = 0;
    while (total < length) {
        size_t chunk = length - total;
        if (chunk > kMaxIoChunk) chunk = kMaxIoChunk;
#ifdef _WIN32
        OVERLAPPED ov;
        std::memset(&ov, 0, sizeof(ov));
        uint64_t pos = offset + total;
        ov.Offset = (DWORD)(pos & 0xFFFFFFFFu);
        ov.OffsetHigh = (DWORD)(pos >> 32);
        DWORD put = 0;
        if (!::WriteFile((HANDLE)handle_, in + total, (DWORD)chunk, &put, &ov)) {
            return Status::from_system((int)::GetLastError(), "WriteFile");
        }
        if (put == 0) return Status(Err::io_error, "WriteFile: wrote 0 bytes");
        total += (size_t)put;
#else
        ssize_t put = ::pwrite(fd_, in + total, chunk, (off_t)(offset + total));
        if (put < 0) {
            if (errno == EINTR) continue;
            return last_error("pwrite");
        }
        if (put == 0) return Status(Err::io_error, "pwrite: wrote 0 bytes");
        total += (size_t)put;
#endif
    }
    return Status::success();
}

Status FileHandle::write_all(const void* data, size_t length)
{
    const uint8_t* in = static_cast<const uint8_t*>(data);
    size_t total = 0;
    while (total < length) {
        size_t chunk = length - total;
        if (chunk > kMaxIoChunk) chunk = kMaxIoChunk;
#ifdef _WIN32
        DWORD put = 0;
        if (!::WriteFile((HANDLE)handle_, in + total, (DWORD)chunk, &put, nullptr)) {
            return Status::from_system((int)::GetLastError(), "WriteFile");
        }
        if (put == 0) return Status(Err::io_error, "WriteFile: wrote 0 bytes");
        total += (size_t)put;
#else
        ssize_t put = ::write(fd_, in + total, chunk);
        if (put < 0) {
            if (errno == EINTR) continue;
            return last_error("write");
        }
        total += (size_t)put;
#endif
    }
    return Status::success();
}

Status FileHandle::truncate(uint64_t size)
{
    if (!is_valid()) return Status(Err::invalid_argument, "truncate: invalid handle");
#ifdef _WIN32
    LARGE_INTEGER li;
    li.QuadPart = (LONGLONG)size;
    if (!::SetFilePointerEx((HANDLE)handle_, li, nullptr, FILE_BEGIN)) return last_error("SetFilePointerEx");
    if (!::SetEndOfFile((HANDLE)handle_)) return last_error("SetEndOfFile");
#else
    if (::ftruncate(fd_, (off_t)size) != 0) return last_error("ftruncate");
#endif
    return Status::success();
}

Status FileHandle::sync()
{
    if (!is_valid()) return Status(Err::invalid_argument, "sync: invalid handle");
#ifdef _WIN32
    if (!::FlushFileBuffers((HANDLE)handle_)) return last_error("FlushFileBuffers");
#else
    if (::fsync(fd_) != 0) return last_error("fsync");
#endif
    return Status::success();
}

Result<uint64_t> FileHandle::size() const
{
    if (!is_valid()) return Status(Err::invalid_argument, "size: invalid handle");
#ifdef _WIN32
    LARGE_INTEGER li;
    if (!::GetFileSizeEx((HANDLE)handle_, &li)) return last_error("GetFileSizeEx");
    return (uint64_t)li.QuadPart;
#else
    struct stat st;
    if (::fstat(fd_, &st) != 0) return last_error("fstat");
    return (uint64_t)st.st_size;
#endif
}

intptr_t FileHandle::native() const noexcept
{
#ifdef _WIN32
    return (intptr_t)handle_;
#else
    return (intptr_t)fd_;
#endif
}

// ---------------------------------------------------------------- 元数据

Result<FileInfo> file_info(const std::string& path)
{
    FileInfo info;
#ifdef _WIN32
    std::wstring wide = widen(path);
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!::GetFileAttributesExW(wide.c_str(), GetFileExInfoStandard, &data)) return last_error("stat '" + path + "'");
    info.is_directory = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    info.is_symlink = (data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
    info.is_regular = !info.is_directory && !info.is_symlink;
    info.size = ((uint64_t)data.nFileSizeHigh << 32) | data.nFileSizeLow;
    uint64_t ticks = ((uint64_t)data.ftLastWriteTime.dwHighDateTime << 32) | data.ftLastWriteTime.dwLowDateTime;
    info.mtime_ns = ticks * 100ull; // FILETIME 100ns
#else
    struct stat st;
    if (::stat(path.c_str(), &st) != 0) return last_error("stat '" + path + "'");
    info.is_directory = S_ISDIR(st.st_mode);
    info.is_regular = S_ISREG(st.st_mode);
    info.size = (uint64_t)st.st_size;
    info.mtime_ns = (uint64_t)st.st_mtime * 1000000000ull + (uint64_t)st.st_mtim.tv_nsec;
#endif
    return info;
}

Result<FileInfo> link_info(const std::string& path)
{
#ifdef _WIN32
    return file_info(path); // Windows 侧用 REPARSE_POINT 属性近似
#else
    FileInfo info;
    struct stat st;
    if (::lstat(path.c_str(), &st) != 0) return last_error("lstat '" + path + "'");
    info.is_directory = S_ISDIR(st.st_mode);
    info.is_regular = S_ISREG(st.st_mode);
    info.is_symlink = S_ISLNK(st.st_mode);
    info.size = (uint64_t)st.st_size;
    info.mtime_ns = (uint64_t)st.st_mtime * 1000000000ull + (uint64_t)st.st_mtim.tv_nsec;
    return info;
#endif
}

Result<bool> path_exists(const std::string& path)
{
    Result<FileInfo> info = link_info(path);
    if (info.ok()) return true;
    if (info.status().code() == Err::not_found) return false;
    return info.status(); // 权限等错误不能当作"不存在"
}

Result<uint64_t> file_size(const std::string& path)
{
    Result<FileInfo> info = file_info(path);
    if (!info.ok()) return info.status();
    if (!info.value().is_regular) return Status(Err::not_regular, "not a regular file: " + path);
    return info.value().size;
}

// ---------------------------------------------------------------- 读

Result<std::vector<uint8_t>> read_all(const std::string& path, ByteRange range, uint64_t max_bytes)
{
    Result<FileInfo> info = file_info(path);
    if (!info.ok()) return info.status();
    if (!info.value().is_regular) return Status(Err::not_regular, "not a regular file: " + path);

    ByteRange clamped{0, 0};
    clamp_range(range, info.value().size, &clamped);
    if (clamped.length > max_bytes) {
        return Status(Err::too_large, "file/range exceeds limit: " + path);
    }
    std::vector<uint8_t> buffer((size_t)clamped.length);
    if (clamped.length == 0) return buffer;

    Result<FileHandle> handle = FileHandle::open_read(path);
    if (!handle.ok()) return handle.status();

    size_t filled = 0;
    while (filled < buffer.size()) {
        Result<size_t> got = handle.value().read_at(clamped.offset + filled, buffer.data() + filled,
                                                    buffer.size() - filled);
        if (!got.ok()) return got.status();
        if (got.value() == 0) break; // 文件被截短
        filled += got.value();
    }
    buffer.resize(filled);
    return buffer;
}

Result<std::string> read_text(const std::string& path, ByteRange range, uint64_t max_bytes)
{
    Result<std::vector<uint8_t>> data = read_all(path, range, max_bytes);
    if (!data.ok()) return data.status();
    return std::string(data.value().begin(), data.value().end());
}

// ---------------------------------------------------------------- 写

Status write_file(const std::string& path, const void* data, size_t length, bool truncate)
{
    Result<FileHandle> handle = FileHandle::open_write(path, truncate);
    if (!handle.ok()) return handle.status();
    Status status = handle.value().write_all(data, length);
    if (!status.ok()) return status;
    return handle.value().close();
}

Status sync_directory(const std::string& directory_path)
{
#ifdef _WIN32
    (void)directory_path; // MoveFileExW + MOVEFILE_WRITE_THROUGH 已覆盖元数据顺序
    return Status::success();
#else
    int fd = ::open(directory_path.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fd < 0) return last_error("open dir '" + directory_path + "'");
    int rc = ::fsync(fd);
    int saved = errno;
    ::close(fd);
    if (rc != 0) return Status::from_system(saved, "fsync dir '" + directory_path + "'");
    return Status::success();
#endif
}

std::string make_temp_path(const std::string& target_path, const char* tag){
    static std::atomic<unsigned> counter{0};
    unsigned id = counter.fetch_add(1);
#ifdef _WIN32
    unsigned long pid = (unsigned long)::GetCurrentProcessId();
#else
    unsigned long pid = (unsigned long)::getpid();
#endif
    char suffix[64];
    std::snprintf(suffix, sizeof(suffix), ".%s.%lu.%u", tag ? tag : "tmp", pid, id);
    return target_path + suffix;
}

Status replace_file(const std::string& temp_path, const std::string& target_path)
{
    return write_atomic_rename(temp_path, target_path);
}

Status write_atomic(const std::string& path, const void* data, size_t length, const AtomicOptions& options)
{
    const std::string temp = make_temp_path(path, "tmp");
    {
        Result<FileHandle> handle = FileHandle::open_write(temp, true);
        if (!handle.ok()) return handle.status();
        Status status = handle.value().write_all(data, length);
        if (!status.ok()) {
            if (!options.keep_temp_on_error) std::remove(temp.c_str());
            return status;
        }
        if (options.fsync_data) {
            status = handle.value().sync();
            if (!status.ok()) {
                if (!options.keep_temp_on_error) std::remove(temp.c_str());
                return status;
            }
        }
        status = handle.value().close();
        if (!status.ok()) {
            if (!options.keep_temp_on_error) std::remove(temp.c_str());
            return status;
        }
    }

    Status moved = write_atomic_rename(temp, path);
    if (!moved.ok()) {
        if (!options.keep_temp_on_error) std::remove(temp.c_str());
        return moved;
    }
#ifndef _WIN32
    if (options.fsync_dir) {
        Status status = sync_directory(path_dirname(path));
        if (!status.ok()) return status; // 文件已就位，但目录未落盘：必须让调用方知道
    }
#endif
    return Status::success();
}

Status copy_file(const std::string& from, const std::string& to, const CopyOptions& options,
                 uint64_t* copied_bytes)
{
    if (copied_bytes) *copied_bytes = 0;
    Result<FileHandle> src = FileHandle::open_read(from);
    if (!src.ok()) return src.status();

    std::vector<uint8_t> buffer((size_t)(options.buffer_size ? options.buffer_size : (1u << 20)));
    const std::string target = options.atomic ? make_temp_path(to, "copy") : to;
    Status status = Status::success();
    uint64_t total = 0;
    {
        Result<FileHandle> dst = FileHandle::open_write(target, true);
        if (!dst.ok()) return dst.status();
        for (;;) {
            Result<size_t> got = src.value().read(buffer.data(), buffer.size());
            if (!got.ok()) { status = got.status(); break; }
            if (got.value() == 0) break;
            status = dst.value().write_all(buffer.data(), got.value());
            if (!status.ok()) break;
            total += got.value();
        }
        if (status.ok() && options.fsync_data) status = dst.value().sync();
        if (status.ok()) status = dst.value().close();
    }
    if (!status.ok()) {
        if (options.atomic) std::remove(target.c_str());
        return status;
    }
    if (options.atomic) {
        Status moved = write_atomic_rename(target, to);
        if (!moved.ok()) { std::remove(target.c_str()); return moved; }
    }
    if (copied_bytes) *copied_bytes = total;
    return Status::success();
}

Result<bool> same_content(const std::string& left, const std::string& right, uint64_t buffer_size)
{
    Result<FileInfo> li = file_info(left);
    if (!li.ok()) return li.status();
    Result<FileInfo> ri = file_info(right);
    if (!ri.ok()) return ri.status();
    if (li.value().size != ri.value().size) return false;
    if (li.value().size == 0) return true;

    Result<FileHandle> lh = FileHandle::open_read(left);
    if (!lh.ok()) return lh.status();
    Result<FileHandle> rh = FileHandle::open_read(right);
    if (!rh.ok()) return rh.status();

    const size_t chunk = (size_t)(buffer_size ? buffer_size : (1u << 20));
    std::vector<uint8_t> a(chunk), b(chunk);
    uint64_t offset = 0;
    while (offset < li.value().size) {
        size_t want = (size_t)((li.value().size - offset) < chunk ? (li.value().size - offset) : chunk);
        Result<size_t> ga = lh.value().read_at(offset, a.data(), want);
        if (!ga.ok()) return ga.status();
        Result<size_t> gb = rh.value().read_at(offset, b.data(), want);
        if (!gb.ok()) return gb.status();
        if (ga.value() != gb.value() || ga.value() != want) {
            return Status(Err::io_error, "short read while comparing");
        }
        if (std::memcmp(a.data(), b.data(), want) != 0) return false;
        offset += want;
    }
    return true;
}

// ---------------------------------------------------------------- 路径

std::string path_join(const std::string& directory, const std::string& name)
{
    if (directory.empty()) return name;
    char last = directory.back();
    if (last == '/' || last == '\\') return directory + name;
#ifdef _WIN32
    return directory + "\\" + name;
#else
    return directory + "/" + name;
#endif
}

std::string path_dirname(const std::string& path)
{
    size_t pos = path.find_last_of("/\\");
    if (pos == std::string::npos) return ".";
    if (pos == 0) return path.substr(0, 1); // "/x" -> "/"
    return path.substr(0, pos);
}

std::string path_basename(const std::string& path)
{
    size_t pos = path.find_last_of("/\\");
    if (pos == std::string::npos) return path;
    return path.substr(pos + 1);
}

} // namespace n_file2
