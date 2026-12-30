#include "fileTree.h"
#include "file_action.h"

#include <algorithm>
#include <cerrno>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <map>
#include <new>
#include <set>
#include <sstream>
#include <utility>

#if WINDOWS_OS
#include <windows.h>
#else
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <unistd.h>
#include <utime.h>
#endif

namespace n_fileTree {

	namespace {

#if WINDOWS_OS
		const char kPathSep = '\\';
#else
		const char kPathSep = '/';
#endif

		bool is_sep_char(char ch)
		{
#if WINDOWS_OS
			return (ch == '/' || ch == '\\') ? true : false;
#else
			return (ch == '/') ? true : false;
#endif
		}

		std::string trim_root_path(const std::string &path)
		{
			std::string out = path;

			while (out.size() > 1 && is_sep_char(out[out.size() - 1]))
			{
#if WINDOWS_OS
				if (out.size() == 3 && out[1] == ':') break;//drive root
				if (out.size() == 2 && out[0] == '\\' && out[1] == '\\') break;//UNC root
#endif
				out.erase(out.size() - 1);
			}
			return out;
		}

		std::string join_path(const std::string &base, const std::string &name)
		{
			std::string out = base;

			if (out.empty()) return name;
			if (!is_sep_char(out[out.size() - 1])) out.push_back(kPathSep);
			out += name;
			return out;
		}

		bool path_is_absolute(const std::string &path)
		{
			if (path.empty()) return false;
#if WINDOWS_OS
			if (is_sep_char(path[0])) return true;
			return (path.size() >= 2 && path[1] == ':') ? true : false;
#else
			return (path[0] == '/') ? true : false;
#endif
		}

		//Returns the final component of a root path for use as the root node label.
		std::string root_label_of(const std::string &path)
		{
			size_t end;
			size_t start;

			if (path == "." || path == "..") return path;
			end = path.size();
			while (end > 1 && is_sep_char(path[end - 1])) end--;
			if (end == 0) return ".";
			if (end == 1 && is_sep_char(path[0])) return path.substr(0, 1);
#if WINDOWS_OS
			if (end == 2 && path[1] == ':') return path.substr(0, 2);
			if (end == 3 && path[1] == ':' && is_sep_char(path[2])) return path.substr(0, 3);
#endif
			start = end;
			while (start > 0 && !is_sep_char(path[start - 1])) start--;
			if (start == end) return path.substr(0, end);
			return path.substr(start, end - start);
		}

		bool is_dot_or_dotdot(const std::string &name)
		{
			return (name == "." || name == "..") ? true : false;
		}

		//Split a relative path into components. Platform separators are used
		//(on Windows both '/' and '\\'). Empty and "." components are ignored;
		//".." is always rejected so callers stay lexically inside the root.
		bool split_relative(const std::string &path, std::vector<std::string> &parts)
		{
			size_t start = 0;
			size_t i;
			bool saw_nul = (path.find('\0') != std::string::npos);

			parts.clear();
			if (saw_nul) return false;
			for (i = 0; i <= path.size(); ++i)
			{
				bool sep = (i == path.size()) ? true : is_sep_char(path[i]);
				if (!sep) continue;
				if (i > start)
				{
					std::string part = path.substr(start, i - start);
					if (part == "..") return false;
					if (part != ".") parts.push_back(part);
				}
				start = i + 1;
			}
			return true;
		}

		std::string join_relative(const std::vector<std::string> &parts, size_t count)
		{
			std::string out;
			size_t i;

			for (i = 0; i < count; ++i)
			{
				if (i) out.push_back(kPathSep);
				out += parts[i];
			}
			return out;
		}

		bool u64_add_saturate(unsigned long long &acc, unsigned long long add, bool &saturated)
		{
			if (ULLONG_MAX - acc < add)
			{
				acc = ULLONG_MAX;
				saturated = true;
				return false;
			}
			acc += add;
			return true;
		}

		std::string uint_text(unsigned long long value)
		{
			char buf[32];

			std::snprintf(buf, sizeof(buf), "%llu", value);
			return std::string(buf);
		}

		std::string int_text(long long value)
		{
			char buf[32];

			std::snprintf(buf, sizeof(buf), "%lld", value);
			return std::string(buf);
		}

		std::string mode_text(unsigned int mode)
		{
			char buf[16];

			std::snprintf(buf, sizeof(buf), "%04o", mode & 07777u);
			return std::string(buf);
		}

		const char *kind_name(FileTreeKind kind)
		{
			switch (kind)
			{
				case FileTreeKind::regular: return "file";
				case FileTreeKind::directory: return "dir";
				case FileTreeKind::symlink: return "link";
				case FileTreeKind::fifo: return "fifo";
				case FileTreeKind::socket: return "socket";
				case FileTreeKind::block_device: return "block";
				case FileTreeKind::char_device: return "char";
				case FileTreeKind::other: return "other";
				default: return "unknown";
			}
		}

		std::string error_text_for_code(int code)
		{
			if (code == 0) return std::string();
#if WINDOWS_OS
			return std::string("win error ") + int_text((long long)code);
#else
			const char *msg = std::strerror(code);
			if (msg == nullptr) return std::string("errno ") + int_text((long long)code);
			return std::string("errno ") + int_text((long long)code) + ": " + msg;
#endif
		}

		// ---- metadata payload ops (tree package custom payload) ----
		int cmp_u64(unsigned long long a, unsigned long long b)
		{
			return (a < b) ? -1 : ((a > b) ? 1 : 0);
		}

		int cmp_i64(long long a, long long b)
		{
			return (a < b) ? -1 : ((a > b) ? 1 : 0);
		}

		int cmp_str(const std::string &a, const std::string &b)
		{
			if (a < b) return -1;
			if (b < a) return 1;
			return 0;
		}

		bool valid_meta_ptr(const void *p, size_t size)
		{
			return (p != nullptr && size == sizeof(FileTreeMeta)) ? true : false;
		}

		int meta_compare_impl(const void *a, size_t a_size, const void *b, size_t b_size)
		{
			const FileTreeMeta *ma;
			const FileTreeMeta *mb;
			int c;

			if (!valid_meta_ptr(a, a_size) || !valid_meta_ptr(b, b_size)) return 0;
			ma = static_cast<const FileTreeMeta *>(a);
			mb = static_cast<const FileTreeMeta *>(b);
			if ((c = cmp_i64((long long)ma->kind, (long long)mb->kind)) != 0) return c;
			if ((c = cmp_u64(ma->mode, mb->mode)) != 0) return c;
			if ((c = cmp_u64(ma->flags, mb->flags)) != 0) return c;
			if ((c = cmp_u64(ma->windows_attributes, mb->windows_attributes)) != 0) return c;
			if ((c = cmp_u64(ma->size, mb->size)) != 0) return c;
			if ((c = cmp_u64(ma->blocks, mb->blocks)) != 0) return c;
			if ((c = cmp_i64(ma->mtime_sec, mb->mtime_sec)) != 0) return c;
			if ((c = cmp_i64(ma->mtime_nsec, mb->mtime_nsec)) != 0) return c;
			if ((c = cmp_i64(ma->atime_sec, mb->atime_sec)) != 0) return c;
			if ((c = cmp_i64(ma->atime_nsec, mb->atime_nsec)) != 0) return c;
			if ((c = cmp_i64(ma->ctime_sec, mb->ctime_sec)) != 0) return c;
			if ((c = cmp_i64(ma->ctime_nsec, mb->ctime_nsec)) != 0) return c;
			if ((c = cmp_u64(ma->dev, mb->dev)) != 0) return c;
			if ((c = cmp_u64(ma->ino, mb->ino)) != 0) return c;
			if ((c = cmp_u64(ma->nlink, mb->nlink)) != 0) return c;
			if ((c = cmp_u64(ma->uid, mb->uid)) != 0) return c;
			if ((c = cmp_u64(ma->gid, mb->gid)) != 0) return c;
			return cmp_str(ma->symlink_target, mb->symlink_target);
		}

		bool meta_equal_impl(const void *a, size_t a_size, const void *b, size_t b_size)
		{
			return (meta_compare_impl(a, a_size, b, b_size) == 0) ? true : false;
		}

		unsigned long long fnv_mix(unsigned long long h, const void *data, size_t size)
		{
			const unsigned char *p = static_cast<const unsigned char *>(data);
			size_t i;

			for (i = 0; i < size; ++i)
			{
				h ^= (unsigned long long)p[i];
				h *= 1099511628211ULL;
			}
			return h;
		}

		unsigned long long fnv_u64(unsigned long long h, unsigned long long v)
		{
			unsigned char buf[8];
			int i;

			for (i = 0; i < 8; ++i) buf[i] = (unsigned char)((v >> (i * 8)) & 0xFFu);
			return fnv_mix(h, buf, sizeof(buf));
		}

		unsigned long long meta_hash_impl(const void *a, size_t a_size)
		{
			const FileTreeMeta *m;
			unsigned long long h = 1469598103934665603ULL;

			if (!valid_meta_ptr(a, a_size)) return h;
			m = static_cast<const FileTreeMeta *>(a);
			h = fnv_u64(h, (unsigned long long)m->kind);
			h = fnv_u64(h, m->mode);
			h = fnv_u64(h, m->flags);
			h = fnv_u64(h, m->windows_attributes);
			h = fnv_u64(h, m->size);
			h = fnv_u64(h, m->blocks);
			h = fnv_u64(h, (unsigned long long)m->mtime_sec);
			h = fnv_u64(h, (unsigned long long)m->mtime_nsec);
			h = fnv_u64(h, (unsigned long long)m->atime_sec);
			h = fnv_u64(h, (unsigned long long)m->atime_nsec);
			h = fnv_u64(h, (unsigned long long)m->ctime_sec);
			h = fnv_u64(h, (unsigned long long)m->ctime_nsec);
			h = fnv_u64(h, m->dev);
			h = fnv_u64(h, m->ino);
			h = fnv_u64(h, m->nlink);
			h = fnv_u64(h, m->uid);
			h = fnv_u64(h, m->gid);
			h = fnv_mix(h, m->symlink_target.data(), m->symlink_target.size());
			return h;
		}

		void *meta_clone_impl(const void *a, size_t a_size)
		{
			if (!valid_meta_ptr(a, a_size)) return nullptr;
			try
			{
				return new FileTreeMeta(*static_cast<const FileTreeMeta *>(a));
			}
			catch (...)
			{
				return nullptr;
			}
		}

		void meta_destroy_impl(void *a, size_t a_size)
		{
			if (a == nullptr) return;
			(void)a_size;
			delete static_cast<FileTreeMeta *>(a);
		}

		const tree_payload_ops &meta_ops()
		{
			static const tree_payload_ops ops =
			{
				"filetree.meta.v1",
				&meta_compare_impl,
				&meta_equal_impl,
				&meta_hash_impl,
				nullptr,
				nullptr,
				&meta_clone_impl,
				&meta_destroy_impl
			};

			return ops;
		}

		bool attach_meta(tree_node *node, const FileTreeMeta &meta)
		{
			FileTreeMeta *owned;
			bool ok = false;
			tree_payload payload;

			if (node == nullptr) return false;
			try
			{
				owned = new FileTreeMeta(meta);
			}
			catch (...)
			{
				return false;
			}
			payload = tree_payload::make_custom(owned, sizeof(FileTreeMeta), &meta_ops(), true, &ok);
			if (!ok)
			{
				delete owned;
				return false;
			}
			node->set_payload(std::move(payload));
			return true;
		}

		//Snapshot comparison fields: name(label) + kind + flags + size + mode +
		//mtime + windows attributes + symlink target. atime/ctime/dev/ino/uid/gid
		//are deliberately excluded so a read or a copy to another volume does not
		//change the snapshot identity.
		int snapshot_compare_impl(const FileTreeMeta *a, const FileTreeMeta *b)
		{
			int c;

			if (a == nullptr && b == nullptr) return 0;
			if (a == nullptr) return -1;
			if (b == nullptr) return 1;
			if ((c = cmp_i64((long long)a->kind, (long long)b->kind)) != 0) return c;
			if ((c = cmp_u64(a->flags & ~(unsigned int)file_tree_flag_error, b->flags & ~(unsigned int)file_tree_flag_error)) != 0) return c;
			if ((c = cmp_u64(a->windows_attributes, b->windows_attributes)) != 0) return c;
			if ((c = cmp_u64(a->size, b->size)) != 0) return c;
			if ((c = cmp_u64(a->mode, b->mode)) != 0) return c;
			if ((c = cmp_i64(a->mtime_sec, b->mtime_sec)) != 0) return c;
			if ((c = cmp_i64(a->mtime_nsec, b->mtime_nsec)) != 0) return c;
			return cmp_str(a->symlink_target, b->symlink_target);
		}

		unsigned long long snapshot_meta_hash(const FileTreeMeta *m)
		{
			unsigned long long h = 1469598103934665603ULL;

			if (m == nullptr) return h;
			h = fnv_u64(h, (unsigned long long)m->kind);
			h = fnv_u64(h, m->flags & ~(unsigned int)file_tree_flag_error);
			h = fnv_u64(h, m->windows_attributes);
			h = fnv_u64(h, m->size);
			h = fnv_u64(h, m->mode);
			h = fnv_u64(h, (unsigned long long)m->mtime_sec);
			h = fnv_u64(h, (unsigned long long)m->mtime_nsec);
			h = fnv_mix(h, m->symlink_target.data(), m->symlink_target.size());
			return h;
		}

		const FileTreeMeta *meta_ptr_of(const tree_node *node)
		{
			if (node == nullptr) return nullptr;
			const tree_payload &p = node->payload;

			if (p.kind() != n_tree_payload::TreePayloadKind::custom) return nullptr;
			if (p.ops() != &meta_ops()) return nullptr;
			if (p.custom_size() != sizeof(FileTreeMeta)) return nullptr;
			if (p.custom_data() == nullptr) return nullptr;
			return static_cast<const FileTreeMeta *>(p.custom_data());
		}

		int snapshot_traits_compare(const tree_node *a, const tree_node *b, void *ctx)
		{
			int c;

			(void)ctx;
			c = snapshot_compare_impl(meta_ptr_of(a), meta_ptr_of(b));
			if (c != 0) return c;
			if (a != nullptr && b != nullptr && a->parent != nullptr && b->parent != nullptr)
			{
				return cmp_str(a->label, b->label);
			}
			return 0;
		}

		bool snapshot_traits_equal(const tree_node *a, const tree_node *b, void *ctx)
		{
			return (snapshot_traits_compare(a, b, ctx) == 0) ? true : false;
		}

		unsigned long long snapshot_traits_hash(const tree_node *a, void *ctx)
		{
			unsigned long long h;

			(void)ctx;
			h = snapshot_meta_hash(meta_ptr_of(a));
			if (a != nullptr && a->parent != nullptr)
			{
				h = fnv_mix(h, "label", 5);
				h = fnv_u64(h, (unsigned long long)a->label.size());
				h = fnv_mix(h, a->label.data(), a->label.size());
			}
			return h;
		}

		n_tree_generic::tree_traits snapshot_traits()
		{
			n_tree_generic::tree_traits t;

			t.ctx = nullptr;
			t.compare_node = &snapshot_traits_compare;
			t.equal_node = &snapshot_traits_equal;
			t.hash_node = &snapshot_traits_hash;
			t.weight_node = nullptr;
			return t;
		}

		// ---- OS metadata acquisition ----
		struct InspectResult
		{
			FileTreeMeta meta;
			bool fatal;//lstat/open failed; no node should be created
			bool error;//recoverable error (readlink/follow), node still created with flag
			int code;
			std::string operation;
		};

#if !WINDOWS_OS
		void fill_posix_time(long long &sec, long long &nsec, const struct timespec &ts)
		{
			sec = (long long)ts.tv_sec;
			nsec = (long long)ts.tv_nsec;
			if (nsec < 0 || nsec >= 1000000000LL)
			{
				long long carry = nsec / 1000000000LL;

				sec += carry;
				nsec -= carry * 1000000000LL;
				if (nsec < 0)
				{
					nsec += 1000000000LL;
					sec -= 1;
				}
			}
		}

		FileTreeKind posix_kind(mode_t mode)
		{
			if (S_ISREG(mode)) return FileTreeKind::regular;
			if (S_ISDIR(mode)) return FileTreeKind::directory;
			if (S_ISLNK(mode)) return FileTreeKind::symlink;
			if (S_ISFIFO(mode)) return FileTreeKind::fifo;
			if (S_ISSOCK(mode)) return FileTreeKind::socket;
			if (S_ISBLK(mode)) return FileTreeKind::block_device;
			if (S_ISCHR(mode)) return FileTreeKind::char_device;
			return FileTreeKind::other;
		}

		void fill_posix_meta(const struct stat &st, FileTreeMeta &meta)
		{
			meta.kind = posix_kind(st.st_mode);
			meta.mode = (unsigned int)(st.st_mode & 07777);
			meta.size = (st.st_size >= 0) ? (unsigned long long)st.st_size : 0ULL;
			meta.blocks = (st.st_blocks > 0) ? (unsigned long long)st.st_blocks : 0ULL;
			fill_posix_time(meta.mtime_sec, meta.mtime_nsec, st.st_mtim);
			fill_posix_time(meta.atime_sec, meta.atime_nsec, st.st_atim);
			fill_posix_time(meta.ctime_sec, meta.ctime_nsec, st.st_ctim);
			meta.dev = (unsigned long long)st.st_dev;
			meta.ino = (unsigned long long)st.st_ino;
			meta.nlink = (unsigned long long)st.st_nlink;
			meta.uid = (unsigned long long)st.st_uid;
			meta.gid = (unsigned long long)st.st_gid;
		}

		bool read_posix_link(const std::string &path, std::string &target, int &code)
		{
			size_t size = 256;
			size_t max_size = 1024 * 1024;

			for (;;)
			{
				std::vector<char> buf(size);
				ssize_t n = ::readlink(path.c_str(), &buf[0], size);

				if (n < 0)
				{
					code = errno;
					return false;
				}
				if ((size_t)n < size)
				{
					target.assign(&buf[0], (size_t)n);
					code = 0;
					return true;
				}
				if (size >= max_size)
				{
					code = ENAMETOOLONG;
					return false;
				}
				size *= 2;
				if (size > max_size) size = max_size;
			}
		}

		InspectResult inspect_posix(const std::string &path, const std::string &name, bool follow_symlinks)
		{
			InspectResult out;
			struct stat lst;
			int rc;

			out.fatal = false;
			out.error = false;
			out.code = 0;
			rc = ::lstat(path.c_str(), &lst);
			if (rc != 0)
			{
				out.fatal = true;
				out.code = errno;
				out.operation = "stat";
				return out;
			}
			fill_posix_meta(lst, out.meta);
			out.meta.flags = 0;
			if (!name.empty() && name[0] == '.') out.meta.flags |= file_tree_flag_hidden;
			if (!(out.meta.mode & 0200u)) out.meta.flags |= file_tree_flag_readonly;
			if (out.meta.mode & 0111u) out.meta.flags |= file_tree_flag_executable;
			if (out.meta.kind == FileTreeKind::symlink)
			{
				std::string target;
				int link_code = 0;

				out.meta.flags |= file_tree_flag_symlink;
				if (read_posix_link(path, target, link_code))
				{
					out.meta.symlink_target = target;
				}
				else
				{
					out.error = true;
					out.code = link_code;
					out.operation = "readlink";
				}
				if (follow_symlinks)
				{
					struct stat st;

					if (::stat(path.c_str(), &st) == 0)
					{
						FileTreeMeta target_meta;

						fill_posix_meta(st, target_meta);
						target_meta.flags = out.meta.flags | file_tree_flag_followed;
						target_meta.symlink_target = out.meta.symlink_target;
						out.meta = target_meta;
					}
					else
					{
						out.error = true;
						out.code = errno;
						out.operation = "follow-stat";
						out.meta.flags |= file_tree_flag_error;
					}
				}
			}
			if (out.error && out.meta.kind == FileTreeKind::symlink)
			{
				out.meta.flags |= file_tree_flag_error;
			}
			return out;
		}
#endif

#if WINDOWS_OS
		long long win_filetime_sec(const FILETIME &ft, long long &nsec)
		{
			unsigned long long v = ((unsigned long long)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
			const unsigned long long epoch = 116444736000000000ULL;//1601->1970 in 100ns

			nsec = 0;
			if (v >= epoch)
			{
				unsigned long long d = v - epoch;

				nsec = (long long)((d % 10000000ULL) * 100ULL);
				return (long long)(d / 10000000ULL);
			}
			else
			{
				unsigned long long d = epoch - v;
				unsigned long long rem = d % 10000000ULL;

				if (rem == 0) return -(long long)(d / 10000000ULL);
				nsec = (long long)((10000000ULL - rem) * 100ULL);
				return -((long long)(d / 10000000ULL) + 1);
			}
		}

		InspectResult inspect_windows(const std::string &path, const std::string &name, bool follow_symlinks)
		{
			InspectResult out;
			HANDLE h;
			BY_HANDLE_FILE_INFORMATION info;
			DWORD open_flags;
			DWORD attrs;
			DWORD orig_attrs;
			bool orig_reparse;

			out.fatal = false;
			out.error = false;
			out.code = 0;
			orig_attrs = GetFileAttributesA(path.c_str());
			orig_reparse = (orig_attrs != INVALID_FILE_ATTRIBUTES &&
				(orig_attrs & FILE_ATTRIBUTE_REPARSE_POINT)) ? true : false;
			open_flags = FILE_FLAG_BACKUP_SEMANTICS;
			if (!follow_symlinks) open_flags |= FILE_FLAG_OPEN_REPARSE_POINT;
			h = CreateFileA(path.c_str(), FILE_READ_ATTRIBUTES,
				FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
				nullptr, OPEN_EXISTING, open_flags, nullptr);
			if (h == INVALID_HANDLE_VALUE)
			{
				out.fatal = true;
				out.code = (int)GetLastError();
				out.operation = "stat";
				return out;
			}
			if (!GetFileInformationByHandle(h, &info))
			{
				out.fatal = true;
				out.code = (int)GetLastError();
				out.operation = "stat";
				CloseHandle(h);
				return out;
			}
			attrs = info.dwFileAttributes;
			out.meta.windows_attributes = (unsigned int)attrs;
			out.meta.flags = 0;
			if (!name.empty() && name[0] == '.') out.meta.flags |= file_tree_flag_hidden;
			if (attrs & FILE_ATTRIBUTE_HIDDEN) out.meta.flags |= file_tree_flag_hidden;
			if (attrs & FILE_ATTRIBUTE_READONLY) out.meta.flags |= file_tree_flag_readonly;
			if ((attrs & FILE_ATTRIBUTE_REPARSE_POINT) || orig_reparse)
			{
				out.meta.flags |= file_tree_flag_reparse | file_tree_flag_symlink;
			}
			if (attrs & FILE_ATTRIBUTE_DIRECTORY)
			{
				out.meta.kind = FileTreeKind::directory;
			}
			else
			{
				out.meta.kind = FileTreeKind::regular;
			}
			if (orig_reparse && !follow_symlinks)
			{
				out.meta.kind = FileTreeKind::symlink;
			}
			if (follow_symlinks && orig_reparse)
			{
				out.meta.flags |= file_tree_flag_followed;
			}
			out.meta.size = ((unsigned long long)info.nFileSizeHigh << 32) | (unsigned long long)info.nFileSizeLow;
			out.meta.blocks = 0;
			out.meta.mtime_sec = win_filetime_sec(info.ftLastWriteTime, out.meta.mtime_nsec);
			out.meta.atime_sec = win_filetime_sec(info.ftLastAccessTime, out.meta.atime_nsec);
			out.meta.ctime_sec = win_filetime_sec(info.ftCreationTime, out.meta.ctime_nsec);
			out.meta.dev = (unsigned long long)info.dwVolumeSerialNumber;
			out.meta.ino = ((unsigned long long)info.nFileIndexHigh << 32) | (unsigned long long)info.nFileIndexLow;
			out.meta.nlink = (unsigned long long)info.nNumberOfLinks;
			out.meta.uid = 0;
			out.meta.gid = 0;
			if (out.meta.flags & (file_tree_flag_symlink | file_tree_flag_reparse))
			{
				std::vector<char> buf(1024);
				DWORD n;

				for (;;)
				{
					n = GetFinalPathNameByHandleA(h, &buf[0], (DWORD)buf.size(),
						FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
					if (n > 0 && (size_t)n < buf.size())
					{
						std::string target(&buf[0], (size_t)n);

						if (target.compare(0, 4, "\\\\?\\") == 0) target.erase(0, 4);
						out.meta.symlink_target = target;
						break;
					}
					if (n >= (DWORD)buf.size() && buf.size() < 32768)
					{
						buf.resize((size_t)n + 1);
						continue;
					}
					out.error = true;
					out.code = (int)GetLastError();
					out.operation = "readlink";
					out.meta.flags |= file_tree_flag_error;
					break;
				}
			}
			CloseHandle(h);
			return out;
		}
#endif

		InspectResult inspect_path(const std::string &path, const std::string &name, bool follow_symlinks)
		{
#if WINDOWS_OS
			return inspect_windows(path, name, follow_symlinks);
#else
			return inspect_posix(path, name, follow_symlinks);
#endif
		}

	}

	FileTreeOptions::FileTreeOptions()
		: max_depth(FILE_TREE_DEFAULT_MAX_DEPTH),
		  max_entries(FILE_TREE_DEFAULT_MAX_ENTRIES),
		  follow_symlinks(false),
		  include_hidden(true),
		  collect_errors(true),
		  sort(FileTreeSort::name)
	{
	}

	FileTreeMeta::FileTreeMeta()
	{
		this->clear();
	}

	void FileTreeMeta::clear()
	{
		this->kind = FileTreeKind::unknown;
		this->mode = 0;
		this->flags = 0;
		this->windows_attributes = 0;
		this->size = 0;
		this->blocks = 0;
		this->mtime_sec = 0;
		this->mtime_nsec = 0;
		this->atime_sec = 0;
		this->atime_nsec = 0;
		this->ctime_sec = 0;
		this->ctime_nsec = 0;
		this->dev = 0;
		this->ino = 0;
		this->nlink = 0;
		this->uid = 0;
		this->gid = 0;
		this->symlink_target.clear();
	}

	std::string FileTreeError::text() const
	{
		std::string out = this->operation + " '" + this->path + "'";

		if (this->code != 0)
		{
			std::string detail = error_text_for_code(this->code);

			if (!detail.empty()) out += ": " + detail;
		}
		else if (this->operation == "limit")
		{
			out += ": entry limit reached";
		}
		else if (this->operation == "depth")
		{
			out += ": depth limit reached";
		}
		else if (this->operation == "alloc")
		{
			out += ": out of memory";
		}
		else if (this->operation == "options")
		{
			out += ": invalid options";
		}
		return out;
	}

	FileTreeStats::FileTreeStats()
	{
		this->clear();
	}

	void FileTreeStats::clear()
	{
		this->entries = 0;
		this->files = 0;
		this->directories = 0;
		this->symlinks = 0;
		this->others = 0;
		this->total_bytes = 0;
		this->total_blocks = 0;
		this->max_depth = 0;
		this->errors = 0;
		this->truncated = false;
		this->bytes_saturated = false;
	}

	FileTreeQuery::FileTreeQuery()
		: pattern(),
		  filter_kind(false),
		  kind(FileTreeKind::unknown),
		  has_min_size(false),
		  min_size(0),
		  has_max_size(false),
		  max_size(0),
		  max_depth(0),
		  include_root(false),
		  case_insensitive(false)
	{
	}

	FileTreeChange::FileTreeChange()
		: kind(FileTreeChangeKind::changed),
		  path(),
		  detail()
	{
	}

	namespace {

		FileTreeMeta *mutable_meta_of(tree_node *node)
		{
			if (node == nullptr) return nullptr;
			tree_payload &p = node->payload;

			if (p.kind() != n_tree_payload::TreePayloadKind::custom) return nullptr;
			if (p.ops() != &meta_ops()) return nullptr;
			if (p.custom_size() != sizeof(FileTreeMeta)) return nullptr;
			if (p.custom_data() == nullptr) return nullptr;
			return const_cast<FileTreeMeta *>(static_cast<const FileTreeMeta *>(p.custom_data()));
		}

		void set_node_flag(tree_node *node, unsigned int flag)
		{
			FileTreeMeta *m = mutable_meta_of(node);

			if (m != nullptr) m->flags |= flag;
		}

		void add_error(std::vector<FileTreeError> &errors, const FileTreeOptions &options,
			const std::string &path, const std::string &operation, int code)
		{
			FileTreeError e;

			if (!options.collect_errors) return;
			e.path = path;
			e.operation = operation;
			e.code = code;
			errors.push_back(e);
		}

		struct ChildCandidate
		{
			std::string name;
			FileTreeMeta meta;

			ChildCandidate() {}
			ChildCandidate(const std::string &n, const FileTreeMeta &m) : name(n), meta(m) {}
		};

		bool candidate_less(const ChildCandidate &a, const ChildCandidate &b, FileTreeSort sort)
		{
			if (sort == FileTreeSort::none) return false;
			if (sort == FileTreeSort::size)
			{
				if (a.meta.size != b.meta.size) return a.meta.size > b.meta.size;
			}
			else if (sort == FileTreeSort::mtime)
			{
				if (a.meta.mtime_sec != b.meta.mtime_sec) return a.meta.mtime_sec > b.meta.mtime_sec;
				if (a.meta.mtime_nsec != b.meta.mtime_nsec) return a.meta.mtime_nsec > b.meta.mtime_nsec;
			}
			return a.name < b.name;
		}

		void sort_candidates(std::vector<ChildCandidate> &entries, FileTreeSort sort)
		{
			if (sort == FileTreeSort::none) return;
			std::sort(entries.begin(), entries.end(),
				[sort](const ChildCandidate &a, const ChildCandidate &b) { return candidate_less(a, b, sort); });
		}

		//Read one directory, inspect each entry, filter hidden entries and stop once
		//`remaining_slots` node candidates are collected. An extra qualifying entry
		//sets *limit_hit (the caller marks the build truncated). dir_error is set
		//when the directory itself cannot be opened/read completely.
		bool list_children(const std::string &dir_path, const FileTreeOptions &options,
			size_t remaining_slots, bool *limit_hit, bool *dir_error,
			std::vector<FileTreeError> &errors, std::vector<ChildCandidate> &out)
		{
			out.clear();
			*limit_hit = false;
			*dir_error = false;

#if WINDOWS_OS
			{
				std::string pattern = join_path(dir_path, "*");
				WIN32_FIND_DATAA data;
				HANDLE h = FindFirstFileA(pattern.c_str(), &data);
				bool first = true;

				if (h == INVALID_HANDLE_VALUE)
				{
					*dir_error = true;
					add_error(errors, options, dir_path, "open-dir", (int)GetLastError());
					return false;
				}
				for (;;)
				{
					std::string name;
					std::string child_path;
					InspectResult r;

					if (first)
					{
						first = false;
					}
					else
					{
						DWORD rc;
						BOOL more = FindNextFileA(h, &data);

						if (!more)
						{
							rc = GetLastError();
							if (rc != ERROR_NO_MORE_FILES)
							{
								*dir_error = true;
								add_error(errors, options, dir_path, "read-dir", (int)rc);
							}
							break;
						}
					}
					name.assign(data.cFileName);
					if (is_dot_or_dotdot(name)) continue;
					child_path = join_path(dir_path, name);
					r = inspect_path(child_path, name, options.follow_symlinks);
					if (r.fatal)
					{
						add_error(errors, options, child_path, r.operation, r.code);
						continue;
					}
					if (r.error) add_error(errors, options, child_path, r.operation, r.code);
					if (!options.include_hidden && (r.meta.flags & file_tree_flag_hidden)) continue;
					if (out.size() >= remaining_slots)
					{
						*limit_hit = true;
						break;
					}
					out.push_back(ChildCandidate(name, r.meta));
				}
				FindClose(h);
				sort_candidates(out, options.sort);
				return true;
			}
#else
			{
				DIR *d;
				struct dirent *e;

				d = ::opendir(dir_path.c_str());
				if (d == nullptr)
				{
					*dir_error = true;
					add_error(errors, options, dir_path, "open-dir", errno);
					return false;
				}
				for (;;)
				{
					std::string name;
					std::string child_path;
					InspectResult r;

					errno = 0;
					e = ::readdir(d);
					if (e == nullptr)
					{
						if (errno != 0)
						{
							*dir_error = true;
							add_error(errors, options, dir_path, "read-dir", errno);
						}
						break;
					}
					name.assign(e->d_name);
					if (is_dot_or_dotdot(name)) continue;
					if (!options.include_hidden && !name.empty() && name[0] == '.') continue;
					child_path = join_path(dir_path, name);
					r = inspect_path(child_path, name, options.follow_symlinks);
					if (r.fatal)
					{
						add_error(errors, options, child_path, r.operation, r.code);
						continue;
					}
					if (r.error) add_error(errors, options, child_path, r.operation, r.code);
					if (!options.include_hidden && (r.meta.flags & file_tree_flag_hidden)) continue;
					if (out.size() >= remaining_slots)
					{
						*limit_hit = true;
						break;
					}
					out.push_back(ChildCandidate(name, r.meta));
				}
				::closedir(d);
				sort_candidates(out, options.sort);
				return true;
			}
#endif
		}

		bool set_node_from_meta(tree_node *node, const FileTreeMeta &meta)
		{
			if (node == nullptr) return false;
			node->type = (int)meta.kind;
			node->property = (int)(meta.mode & 07777u);
			if (meta.kind == FileTreeKind::regular && meta.size <= (unsigned long long)LLONG_MAX)
			{
				node->value = (long long)meta.size;
			}
			else
			{
				node->value = 0;
			}
			return attach_meta(node, meta);
		}

		//Lexical resolution of a relative path against the current tree, requiring
		//every existing intermediate component to be a real directory node.
		bool resolve_existing(CfileTree &tree, const std::string &rel, std::vector<std::string> &parts,
			tree_node *&out, std::string &error)
		{
			tree_node *cur = tree.root();
			size_t i;

			out = nullptr;
			if (!tree.built() || cur == nullptr)
			{
				error = "tree is not built";
				return false;
			}
			if (rel.empty())
			{
				error = "empty relative path";
				return false;
			}
			if (path_is_absolute(rel))
			{
				error = "absolute path is not allowed for this operation";
				return false;
			}
			if (!split_relative(rel, parts) || parts.empty())
			{
				error = "invalid relative path";
				return false;
			}
			for (i = 0; i < parts.size(); ++i)
			{
				tree_node *next = nullptr;
				size_t j;

				for (j = 0; j < cur->sub_node_count(); ++j)
				{
					tree_node *child = cur->child(j);

					if (child != nullptr && child->label == parts[i])
					{
						next = child;
						break;
					}
				}
				if (next == nullptr)
				{
					error = "path not found in tree: " + join_relative(parts, parts.size());
					return false;
				}
				if (i + 1 < parts.size())
				{
					const FileTreeMeta *im = CfileTree::meta_of(next);

					if (im == nullptr || im->kind != FileTreeKind::directory ||
						(im->flags & file_tree_flag_symlink))
					{
						error = "path component is not a real directory: " + parts[i];
						return false;
					}
				}
				cur = next;
			}
			out = cur;
			return true;
		}

		//Resolve a path whose final component may not exist yet; all existing
		//ancestors must be real directories (never symlinks). Writes the resolved
		//parent node + final name and the platform path of the parent.
		bool resolve_parent(CfileTree &tree, const std::string &rel, std::vector<std::string> &parts,
			tree_node *&parent, std::string &leaf, std::string &parent_path, std::string &error)
		{
			size_t i;

			parent = nullptr;
			leaf.clear();
			parent_path.clear();
			if (!tree.built() || tree.root() == nullptr)
			{
				error = "tree is not built";
				return false;
			}
			if (rel.empty())
			{
				error = "empty relative path";
				return false;
			}
			if (path_is_absolute(rel))
			{
				error = "absolute path is not allowed for this operation";
				return false;
			}
			if (!split_relative(rel, parts) || parts.empty())
			{
				error = "invalid relative path";
				return false;
			}
			parent = tree.root();
			parent_path = tree.path_of(parent);
			for (i = 0; i + 1 < parts.size(); ++i)
			{
				tree_node *next = nullptr;
				const FileTreeMeta *m = nullptr;
				size_t j;

				for (j = 0; j < parent->sub_node_count(); ++j)
				{
					tree_node *child = parent->child(j);

					if (child != nullptr && child->label == parts[i])
					{
						next = child;
						break;
					}
				}
				if (next == nullptr)
				{
					error = "parent directory not found in tree: " + join_relative(parts, i + 1);
					return false;
				}
				m = CfileTree::meta_of(next);
				if (m == nullptr)
				{
					error = "missing metadata for path: " + join_relative(parts, i + 1);
					return false;
				}
				if (m->kind != FileTreeKind::directory || (m->flags & file_tree_flag_symlink))
				{
					error = "path component is not a real directory: " + parts[i];
					return false;
				}
				parent = next;
				parent_path = tree.path_of(parent);
			}
			leaf = parts[parts.size() - 1];
			return true;
		}
	}

	int CfileTree::my_init(void *p)
	{
		(void)p;
		this->name = "CfileTree";
		this->alias = "fileTree";
		return 0;
	}

	CfileTree::CfileTree()
	{
		this->built_ = false;
		this->truncated_ = false;
		this->my_init();
	}

	CfileTree::CfileTree(const CfileTree &other)
		: Object(other),
		  tree_(other.tree_),
		  root_path_(other.root_path_),
		  options_(other.options_),
		  errors_(other.errors_),
		  stats_(other.stats_),
		  built_(other.built_),
		  truncated_(other.truncated_)
	{
		this->my_init();
		this->name = other.name;
		this->alias = other.alias;
	}

	CfileTree &CfileTree::operator = (const CfileTree &other)
	{
		if (this == &other) return *this;
		this->tree_ = other.tree_;
		this->root_path_ = other.root_path_;
		this->options_ = other.options_;
		this->errors_ = other.errors_;
		this->stats_ = other.stats_;
		this->built_ = other.built_;
		this->truncated_ = other.truncated_;
		return *this;
	}

	CfileTree::~CfileTree()
	{
	}

	void CfileTree::clear()
	{
		this->tree_.clear();
		this->root_path_.clear();
		this->options_ = FileTreeOptions();
		this->errors_.clear();
		this->stats_.clear();
		this->built_ = false;
		this->truncated_ = false;
	}

	const FileTreeMeta *CfileTree::meta_of(const tree_node *node)
	{
		return meta_ptr_of(node);
	}

	bool CfileTree::kind_is_dir(const tree_node *node)
	{
		const FileTreeMeta *m = meta_of(node);

		return (m != nullptr && m->kind == FileTreeKind::directory) ? true : false;
	}

	bool CfileTree::kind_is_file(const tree_node *node)
	{
		const FileTreeMeta *m = meta_of(node);

		return (m != nullptr && m->kind == FileTreeKind::regular) ? true : false;
	}

	tree_node *CfileTree::root() const
	{
		if (this->tree_.root_count() != 1) return nullptr;
		return this->tree_.root(0);
	}

	std::string CfileTree::name_of(const tree_node *node) const
	{
		if (node == nullptr) return std::string();
		if (node == this->root()) return root_label_of(this->root_path_);
		return node->label;
	}

	std::string CfileTree::relative_path_of(const tree_node *node) const
	{
		std::vector<std::string> parts;
		const tree_node *cur = node;
		const tree_node *r = this->root();
		std::string out;

		if (node == nullptr || r == nullptr) return std::string();
		while (cur != nullptr && cur != r)
		{
			parts.push_back(cur->label);
			cur = cur->parent;
		}
		if (cur != r) return std::string();
		if (parts.empty()) return ".";
		for (size_t i = parts.size(); i > 0; --i)
		{
			if (!out.empty()) out.push_back(kPathSep);
			out += parts[i - 1];
		}
		return out;
	}

	std::string CfileTree::path_of(const tree_node *node) const
	{
		std::string rel;

		if (node == nullptr) return std::string();
		if (node == this->root()) return this->root_path_;
		rel = this->relative_path_of(node);
		if (rel.empty()) return std::string();
		return join_path(this->root_path_, rel);
	}

	size_t CfileTree::depth_of(const tree_node *node) const
	{
		size_t depth = 0;
		const tree_node *r = this->root();

		if (node == nullptr || r == nullptr) return 0;
		while (node != nullptr && node != r)
		{
			depth++;
			node = node->parent;
		}
		return depth;
	}

	tree_node *CfileTree::node_at(const std::string &path) const
	{
		std::string rel = path;
		std::string root_trim = this->root_path_;
		std::vector<std::string> parts;
		tree_node *cur = this->root();

		if (cur == nullptr || !this->built_) return nullptr;
		if (rel.empty() || rel == ".") return cur;
		if (path_is_absolute(rel))
		{
			std::string root_abs = root_trim;
			size_t n = root_abs.size();
			bool prefix = false;
			bool root_is_sep;

			if (!path_is_absolute(root_abs)) return nullptr;
			root_is_sep = (n > 0 && is_sep_char(root_abs[n - 1])) ? true : false;
			if (rel.size() > n && rel.compare(0, n, root_abs) == 0 &&
				(root_is_sep || is_sep_char(rel[n])))
			{
				prefix = true;
				rel = rel.substr(n);
				if (!rel.empty() && is_sep_char(rel[0])) rel.erase(0, 1);
			}
			else if (rel == root_abs)
			{
				return cur;
			}
			if (!prefix) return nullptr;
		}
		if (rel.empty() || rel == ".") return cur;
		if (!split_relative(rel, parts)) return nullptr;
		for (size_t i = 0; i < parts.size(); ++i)
		{
			tree_node *next = nullptr;

			for (size_t j = 0; j < cur->sub_node_count(); ++j)
			{
				tree_node *child = cur->child(j);

				if (child != nullptr && child->label == parts[i])
				{
					next = child;
					break;
				}
			}
			if (next == nullptr) return nullptr;
			cur = next;
		}
		return cur;
	}

	int CfileTree::build(const std::string &path, const FileTreeOptions &options)
	{
		struct BuildFrame
		{
			tree_node *node;
			std::string path;
			int depth;
			std::vector<ChildCandidate> children;
			size_t next;
			bool listed;
		};

		this->clear();
		this->root_path_ = trim_root_path(path);
		this->options_ = options;
		this->built_ = false;
		if (this->root_path_.empty())
		{
			add_error(this->errors_, this->options_, path, "options", 0);
			return -1;
		}
		if (this->root_path_.find('\0') != std::string::npos)
		{
			add_error(this->errors_, this->options_, this->root_path_, "options", 0);
			return -1;
		}
		if (this->options_.max_entries == 0 || this->options_.max_entries > (size_t)FILE_TREE_MAX_ENTRIES)
		{
			add_error(this->errors_, this->options_, this->root_path_, "options", 0);
			return -1;
		}
		if (this->options_.max_depth != FILE_TREE_DEFAULT_MAX_DEPTH &&
			this->options_.max_depth > (size_t)FILE_TREE_HARD_DEPTH_MAX)
		{
			add_error(this->errors_, this->options_, this->root_path_, "options", 0);
			return -1;
		}
		try
		{
			std::string label = ".";
			InspectResult root_info = inspect_path(this->root_path_, root_label_of(this->root_path_), this->options_.follow_symlinks);
			tree_node *r;
			size_t max_depth_eff;
			std::set<std::pair<unsigned long long, unsigned long long> > visited;
			std::vector<BuildFrame> stack;
			size_t pending = 0;
			bool stop_listing = false;

			if (root_info.fatal)
			{
				add_error(this->errors_, this->options_, this->root_path_, root_info.operation, root_info.code);
				return -1;
			}
			if (root_info.error)
			{
				add_error(this->errors_, this->options_, this->root_path_, root_info.operation, root_info.code);
				root_info.meta.flags |= file_tree_flag_error;
				if (this->options_.follow_symlinks && root_info.meta.kind == FileTreeKind::symlink)
				{
					/* --follow was requested but the root link itself could not be
					   followed (e.g. dangling): treat as a root failure. */
					return -1;
				}
			}
			/* The root node is always included regardless of --no-hidden and its
			   name is normalized to "." in snapshots; the hidden bit therefore
			   depends on how the root path was spelled and is cleared here. */
			root_info.meta.flags &= ~(unsigned int)file_tree_flag_hidden;
			r = this->tree_.new_root(0, label);
			if (r == nullptr || !set_node_from_meta(r, root_info.meta))
			{
				if (r != nullptr) this->tree_.remove_root(r, true);
				add_error(this->errors_, this->options_, this->root_path_, "alloc", 0);
				this->tree_.clear();
				return -1;
			}
			if ((root_info.meta.kind == FileTreeKind::directory) &&
				(root_info.meta.dev != 0 || root_info.meta.ino != 0))
			{
				visited.insert(std::make_pair(root_info.meta.dev, root_info.meta.ino));
			}
			max_depth_eff = (this->options_.max_depth == FILE_TREE_DEFAULT_MAX_DEPTH)
				? (size_t)FILE_TREE_HARD_DEPTH_MAX : this->options_.max_depth;
			{
				BuildFrame root_frame;

				root_frame.node = r;
				root_frame.path = this->root_path_;
				root_frame.depth = 0;
				root_frame.next = 0;
				root_frame.listed = false;
				stack.push_back(root_frame);
			}
			while (!stack.empty())
			{
				BuildFrame &f = stack.back();

				if (!f.listed)
				{
					const FileTreeMeta *fm;
					size_t used;
					size_t remaining;
					std::vector<ChildCandidate> children;
					bool limit_hit = false;
					bool dir_error = false;

					f.listed = true;
					if (stop_listing)
					{
						stack.pop_back();
						continue;
					}
					fm = meta_of(f.node);
					if (fm == nullptr || fm->kind != FileTreeKind::directory)
					{
						stack.pop_back();
						continue;
					}
					if ((size_t)f.depth >= max_depth_eff)
					{
						if (this->options_.max_depth == FILE_TREE_DEFAULT_MAX_DEPTH)
						{
							this->truncated_ = true;
							add_error(this->errors_, this->options_, f.path, "depth", 0);
						}
						stack.pop_back();
						continue;
					}
					used = this->tree_.size() + pending;
					remaining = (used < this->options_.max_entries) ? (this->options_.max_entries - used) : 0;
					list_children(f.path, this->options_, remaining, &limit_hit, &dir_error,
						this->errors_, children);
					if (dir_error)
					{
						set_node_flag(f.node, file_tree_flag_error);
						if (f.node == r)
						{
							/* The root directory itself could not be opened/read:
							   treat it as a root failure instead of an empty success. */
							this->tree_.clear();
							return -1;
						}
					}
					if (limit_hit)
					{
						this->truncated_ = true;
						stop_listing = true;
						add_error(this->errors_, this->options_, f.path, "limit", 0);
					}
					pending += children.size();
					f.children = std::move(children);
					f.next = 0;
				}
				if (f.next >= f.children.size())
				{
					stack.pop_back();
					continue;
				}
				{
					ChildCandidate cand = std::move(f.children[f.next]);
					tree_node *parent_node = f.node;
					std::string parent_path = f.path;
					int child_depth = f.depth + 1;
					tree_node *child;

					f.next++;
					if (pending > 0) pending--;
					child = this->tree_.new_child(parent_node, 0, cand.name);
					if (child == nullptr)
					{
						add_error(this->errors_, this->options_, join_path(parent_path, cand.name), "alloc", 0);
						continue;
					}
					if (!set_node_from_meta(child, cand.meta))
					{
						this->tree_.remove_node(child, true);
						add_error(this->errors_, this->options_, join_path(parent_path, cand.name), "alloc", 0);
						continue;
					}
					if (cand.meta.kind == FileTreeKind::directory)
					{
						bool cycle = false;

						if (cand.meta.dev != 0 || cand.meta.ino != 0)
						{
							if (visited.find(std::make_pair(cand.meta.dev, cand.meta.ino)) != visited.end())
							{
								cycle = true;
							}
							else
							{
								visited.insert(std::make_pair(cand.meta.dev, cand.meta.ino));
							}
						}
						if (cycle)
						{
							set_node_flag(child, file_tree_flag_cycle);
						}
						else if (!stop_listing)
						{
							if ((size_t)child_depth < max_depth_eff)
							{
								BuildFrame child_frame;

								child_frame.node = child;
								child_frame.path = join_path(parent_path, cand.name);
								child_frame.depth = child_depth;
								child_frame.next = 0;
								child_frame.listed = false;
								stack.push_back(child_frame);
							}
							else if (this->options_.max_depth == FILE_TREE_DEFAULT_MAX_DEPTH)
							{
								this->truncated_ = true;
								add_error(this->errors_, this->options_, join_path(parent_path, cand.name), "depth", 0);
							}
						}
					}
				}
			}
			this->built_ = true;
			this->refresh_stats();
			return 0;
		}
		catch (const std::bad_alloc &)
		{
			this->tree_.clear();
			this->built_ = false;
			add_error(this->errors_, this->options_, this->root_path_, "alloc", 0);
			return -1;
		}
		catch (const std::exception &)
		{
			this->tree_.clear();
			this->built_ = false;
			add_error(this->errors_, this->options_, this->root_path_, "alloc", 0);
			return -1;
		}
		catch (...)
		{
			this->tree_.clear();
			this->built_ = false;
			add_error(this->errors_, this->options_, this->root_path_, "alloc", 0);
			return -1;
		}
	}

	int CfileTree::build(const char *path, const FileTreeOptions &options)
	{
		if (path == nullptr)
		{
			this->clear();
			add_error(this->errors_, options, std::string(), "options", 0);
			return -1;
		}
		return this->build(std::string(path), options);
	}

	int CfileTree::rebuild()
	{
		if (this->root_path_.empty())
		{
			this->clear();
			add_error(this->errors_, this->options_, std::string(), "options", 0);
			return -1;
		}
		FileTreeOptions opt = this->options_;
		std::string root = this->root_path_;

		return this->build(root, opt);
	}

	void CfileTree::refresh_stats()
	{
		FileTreeStats st;
		std::vector<tree_node *> nodes = this->tree_.preorder();
		size_t i;

		for (i = 0; i < nodes.size(); ++i)
		{
			tree_node *node = nodes[i];
			const FileTreeMeta *m = meta_of(node);

			st.entries++;
			if (m == nullptr)
			{
				st.others++;
				continue;
			}
			if (m->kind == FileTreeKind::regular)
			{
				st.files++;
				u64_add_saturate(st.total_bytes, m->size, st.bytes_saturated);
				u64_add_saturate(st.total_blocks, m->blocks, st.bytes_saturated);
			}
			else if (m->kind == FileTreeKind::directory)
			{
				st.directories++;
				u64_add_saturate(st.total_blocks, m->blocks, st.bytes_saturated);
			}
			else if (m->kind == FileTreeKind::symlink)
			{
				st.symlinks++;
			}
			else
			{
				st.others++;
			}
		}
		{
			int h = this->tree_.height();

			st.max_depth = (h > 0) ? (size_t)(h - 1) : 0;
		}
		st.errors = this->errors_.size();
		st.truncated = this->truncated_;
		this->stats_ = st;
	}

	bool CfileTree::glob_match(const char *name, const char *pattern, bool case_insensitive)
	{
		const unsigned char *n;
		const unsigned char *p;
		const unsigned char *star = nullptr;
		const unsigned char *mark = nullptr;

		if (name == nullptr || pattern == nullptr) return false;
		n = reinterpret_cast<const unsigned char *>(name);
		p = reinterpret_cast<const unsigned char *>(pattern);
		while (*n != 0)
		{
			unsigned char nc = *n;
			unsigned char pc = *p;

			if (case_insensitive)
			{
				if (nc >= 'A' && nc <= 'Z') nc = (unsigned char)(nc - 'A' + 'a');
				if (pc >= 'A' && pc <= 'Z') pc = (unsigned char)(pc - 'A' + 'a');
			}
			if (pc == '?' || pc == nc)
			{
				n++;
				p++;
				continue;
			}
			if (*p == '*')
			{
				star = p++;
				mark = n;
				continue;
			}
			if (star != nullptr)
			{
				p = star + 1;
				n = ++mark;
				continue;
			}
			return false;
		}
		while (*p == '*') p++;
		return (*p == 0) ? true : false;
	}

	std::vector<tree_node *> CfileTree::find(const FileTreeQuery &query) const
	{
		std::vector<tree_node *> out;
		std::vector<tree_node *> nodes = this->tree_.preorder();
		tree_node *r = this->root();
		size_t i;

		if (r == nullptr) return out;
		for (i = 0; i < nodes.size(); ++i)
		{
			tree_node *node = nodes[i];
			const FileTreeMeta *m;
			size_t depth;

			if (node == r && !query.include_root) continue;
			depth = (query.max_depth > 0) ? this->depth_of(node) : 0;
			if (query.max_depth > 0 && depth > query.max_depth) continue;
			m = meta_of(node);
			if (m == nullptr) continue;
			if (query.filter_kind && m->kind != query.kind) continue;
			if (query.has_min_size && m->size < query.min_size) continue;
			if (query.has_max_size && m->size > query.max_size) continue;
			if (!query.pattern.empty() && !CfileTree::glob_match(node->label.c_str(), query.pattern.c_str(), query.case_insensitive))
			{
				continue;
			}
			out.push_back(node);
		}
		return out;
	}

	tree_node *CfileTree::lca_nodes(tree_node *a, tree_node *b) const
	{
		if (a == nullptr || b == nullptr) return nullptr;
		if (this->tree_.owned_nodes.find(a) == this->tree_.owned_nodes.end() ||
			this->tree_.owned_nodes.find(b) == this->tree_.owned_nodes.end()) return nullptr;
		return Ctree_algo::lca(a, b);
	}

	int CfileTree::distance_nodes(const tree_node *a, const tree_node *b) const
	{
		if (a == nullptr || b == nullptr) return -1;
		if (this->tree_.owned_nodes.find(const_cast<tree_node *>(a)) == this->tree_.owned_nodes.end() ||
			this->tree_.owned_nodes.find(const_cast<tree_node *>(b)) == this->tree_.owned_nodes.end()) return -1;
		return Ctree_algo::distance(a, b);
	}

	tree_node *CfileTree::lca_paths(const std::string &path_a, const std::string &path_b) const
	{
		tree_node *a = this->node_at(path_a);
		tree_node *b = this->node_at(path_b);

		if (a == nullptr || b == nullptr) return nullptr;
		return this->lca_nodes(a, b);
	}

	int CfileTree::distance_paths(const std::string &path_a, const std::string &path_b) const
	{
		tree_node *a = this->node_at(path_a);
		tree_node *b = this->node_at(path_b);

		if (a == nullptr || b == nullptr) return -1;
		return this->distance_nodes(a, b);
	}

	bool CfileTree::snapshot_hash(unsigned long long &out) const
	{
		tree_node *r = this->root();
		n_tree_generic::tree_traits traits;

		if (r == nullptr) return false;
		traits = snapshot_traits();
		return n_tree_generic::Ctree_generic::content_hash(this->tree_, out, &traits,
			(unsigned)n_tree_generic::tree_match_values);
	}

	bool CfileTree::same_snapshot(const CfileTree &other) const
	{
		tree_node *ra = this->root();
		tree_node *rb = other.root();
		n_tree_generic::tree_traits traits;

		if (ra == nullptr || rb == nullptr) return false;
		traits = snapshot_traits();
		return n_tree_generic::Ctree_generic::equal(ra, rb, &traits,
			(unsigned)n_tree_generic::tree_match_values);
	}

	bool CfileTree::diff(const CfileTree &other, std::vector<FileTreeChange> &out) const
	{
		std::map<std::string, tree_node *> a_nodes;
		std::map<std::string, tree_node *> b_nodes;
		std::vector<tree_node *> a_order = this->tree_.preorder();
		std::vector<tree_node *> b_order = other.tree_.preorder();
		size_t i;

		out.clear();
		if (this->root() == nullptr || other.root() == nullptr) return false;
		for (i = 0; i < a_order.size(); ++i)
		{
			a_nodes[this->relative_path_of(a_order[i])] = a_order[i];
		}
		for (i = 0; i < b_order.size(); ++i)
		{
			b_nodes[other.relative_path_of(b_order[i])] = b_order[i];
		}
		for (i = 0; i < a_order.size(); ++i)
		{
			tree_node *an = a_order[i];
			std::string path = this->relative_path_of(an);
			std::map<std::string, tree_node *>::const_iterator it = b_nodes.find(path);

			if (it == b_nodes.end())
			{
				FileTreeChange ch;

				ch.kind = FileTreeChangeKind::removed;
				ch.path = path;
				out.push_back(ch);
			}
			else
			{
				tree_node *bn = it->second;
				const FileTreeMeta *am = meta_of(an);
				const FileTreeMeta *bm = meta_of(bn);
				std::string detail;

				if (an != this->root() && an->label != bn->label) detail = "name";
				if (snapshot_compare_impl(am, bm) != 0)
				{
					if (!detail.empty()) detail += ",";
					detail += "metadata";
				}
				if (!detail.empty())
				{
					FileTreeChange ch;

					ch.kind = FileTreeChangeKind::changed;
					ch.path = path;
					ch.detail = detail;
					out.push_back(ch);
				}
			}
		}
		for (i = 0; i < b_order.size(); ++i)
		{
			std::string path = other.relative_path_of(b_order[i]);

			if (a_nodes.find(path) == a_nodes.end())
			{
				FileTreeChange ch;

				ch.kind = FileTreeChangeKind::added;
				ch.path = path;
				out.push_back(ch);
			}
		}
		return true;
	}

	bool CfileTree::check(bool live, std::vector<std::string> &issues) const
	{
		tree_node *r = this->root();
		std::vector<tree_node *> nodes = this->tree_.preorder();
		std::set<tree_node *> seen;
		FileTreeStats expect;
		size_t i;

		issues.clear();
		if (!this->built_ || r == nullptr)
		{
			issues.push_back("tree is not built");
			return false;
		}
		if (this->tree_.root_count() != 1)
		{
			issues.push_back("tree must have exactly one root");
			return false;
		}
		if (this->tree_.owned_nodes.find(r) == this->tree_.owned_nodes.end())
		{
			issues.push_back("root node is not owned by the tree");
		}
		if (this->tree_.list.empty() || this->tree_.list.front() != r)
		{
			issues.push_back("root node is not the tree list root");
		}
		if (Ctree_algo::has_cycle(r))
		{
			issues.push_back("tree contains a cycle or a broken parent link");
		}
		if (nodes.size() != this->tree_.size())
		{
			issues.push_back("preorder node count does not match tree size");
		}
		for (i = 0; i < nodes.size(); ++i)
		{
			tree_node *node = nodes[i];
			const FileTreeMeta *m = meta_of(node);

			if (node == nullptr)
			{
				issues.push_back("tree contains a null node");
				continue;
			}
			if (!seen.insert(node).second)
			{
				issues.push_back("tree contains a shared/duplicate node: " + node->label);
				continue;
			}
			if (this->tree_.owned_nodes.find(node) == this->tree_.owned_nodes.end())
			{
				issues.push_back("node not owned by tree: " + node->label);
			}
			if (m == nullptr)
			{
				issues.push_back("missing metadata on node: " + node->label);
				continue;
			}
			if (node->type != (int)m->kind)
			{
				issues.push_back("type mismatch on node: " + this->relative_path_of(node));
			}
			if (node->property != (int)(m->mode & 07777u))
			{
				issues.push_back("mode mismatch on node: " + this->relative_path_of(node));
			}
			{
				long long expected_value = 0;

				if (m->kind == FileTreeKind::regular && m->size <= (unsigned long long)LLONG_MAX)
				{
					expected_value = (long long)m->size;
				}
				if (node->value != expected_value)
				{
					issues.push_back("value/size mismatch on node: " + this->relative_path_of(node));
				}
			}
			if (node == r && node->label != ".")
			{
				issues.push_back("root label is not normalized to '.'");
			}
			expect.entries++;
			if (m->kind == FileTreeKind::regular)
			{
				expect.files++;
				u64_add_saturate(expect.total_bytes, m->size, expect.bytes_saturated);
				u64_add_saturate(expect.total_blocks, m->blocks, expect.bytes_saturated);
			}
			else if (m->kind == FileTreeKind::directory) expect.directories++;
			else if (m->kind == FileTreeKind::symlink) expect.symlinks++;
			else expect.others++;
			if (node == r)
			{
				if (node->parent != nullptr) issues.push_back("root has a parent pointer");
			}
			else
			{
				if (node->parent == nullptr)
				{
					issues.push_back("non-root node has no parent: " + node->label);
				}
				else
				{
					if (this->tree_.owned_nodes.find(node->parent) == this->tree_.owned_nodes.end())
					{
						issues.push_back("parent node not owned by tree: " + node->label);
					}
					if (seen.find(node->parent) == seen.end() && node->parent != r)
					{
						issues.push_back("parent was not reached before child: " + this->relative_path_of(node));
					}
				}
			}
			{
				size_t j;

				for (j = 0; j < node->sub_node_count(); ++j)
				{
					tree_node *child = node->child(j);

					if (child == nullptr)
					{
						issues.push_back("null child under: " + node->label);
					}
					else if (child->parent != node)
					{
						issues.push_back("child parent pointer mismatch: " + child->label);
					}
				}
			}
		}
		if (this->tree_.owned_nodes.size() != nodes.size())
		{
			issues.push_back("owned node count does not match reachable node count");
		}
		{
			int h = this->tree_.height();

			expect.max_depth = (h > 0) ? (size_t)(h - 1) : 0;
		}
		if (expect.entries != this->stats_.entries || expect.files != this->stats_.files ||
			expect.directories != this->stats_.directories || expect.symlinks != this->stats_.symlinks ||
			expect.others != this->stats_.others || expect.total_bytes != this->stats_.total_bytes ||
			expect.total_blocks != this->stats_.total_blocks || expect.max_depth != this->stats_.max_depth)
		{
			issues.push_back("cached stats are out of date; call refresh_stats()");
		}
		if (this->stats_.errors != this->errors_.size())
		{
			issues.push_back("cached error count is out of date");
		}
		{
			unsigned long long h = 0;

			if (!this->snapshot_hash(h)) issues.push_back("snapshot hash failed (malformed tree)");
		}
		for (i = 0; i < this->errors_.size(); ++i)
		{
			issues.push_back(std::string("build error: ") + this->errors_[i].text());
		}
		if (this->truncated_)
		{
			issues.push_back("build was truncated by the entry/depth safety limit");
		}
		if (live)
		{
			CfileTree fresh;
			std::vector<FileTreeChange> changes;
			int rc = fresh.build(this->root_path_, this->options_);

			if (rc != 0)
			{
				issues.push_back("live rebuild failed");
				for (i = 0; i < fresh.errors().size(); ++i)
				{
					issues.push_back(std::string("live error: ") + fresh.errors()[i].text());
				}
			}
			else if (this->diff(fresh, changes))
			{
				for (i = 0; i < changes.size(); ++i)
				{
					const FileTreeChange &ch = changes[i];

					if (ch.kind == FileTreeChangeKind::removed)
					{
						issues.push_back("missing in filesystem: " + ch.path);
					}
					else if (ch.kind == FileTreeChangeKind::added)
					{
						issues.push_back("added in filesystem: " + ch.path);
					}
					else
					{
						issues.push_back("changed in filesystem: " + ch.path + " (" + ch.detail + ")");
					}
				}
			}
			else
			{
				issues.push_back("live comparison failed");
			}
		}
		return issues.empty();
	}

	namespace {

		std::string json_quote(const std::string &in)
		{
			static const char hex[] = "0123456789abcdef";
			std::string out;
			size_t i = 0;

			out.push_back('"');
			while (i < in.size())
			{
				unsigned char c = (unsigned char)in[i];

				if (c == '"')
				{
					out += "\\\"";
					i++;
					continue;
				}
				if (c == '\\')
				{
					out += "\\\\";
					i++;
					continue;
				}
				if (c == '\b') { out += "\\b"; i++; continue; }
				if (c == '\f') { out += "\\f"; i++; continue; }
				if (c == '\n') { out += "\\n"; i++; continue; }
				if (c == '\r') { out += "\\r"; i++; continue; }
				if (c == '\t') { out += "\\t"; i++; continue; }
				if (c < 0x20)
				{
					out += "\\u00";
					out.push_back(hex[(c >> 4) & 0x0Fu]);
					out.push_back(hex[c & 0x0Fu]);
					i++;
					continue;
				}
				if (c < 0x80)
				{
					out.push_back((char)c);
					i++;
					continue;
				}
				{
					size_t need = 0;
					unsigned int cp = 0;

					if ((c & 0xE0u) == 0xC0u) { need = 2; cp = (unsigned int)(c & 0x1Fu); }
					else if ((c & 0xF0u) == 0xE0u) { need = 3; cp = (unsigned int)(c & 0x0Fu); }
					else if ((c & 0xF8u) == 0xF0u) { need = 4; cp = (unsigned int)(c & 0x07u); }
					if (need != 0 && i + need <= in.size())
					{
						size_t k;
						bool ok = true;

						for (k = 1; k < need; ++k)
						{
							unsigned char cc = (unsigned char)in[i + k];

							if ((cc & 0xC0u) != 0x80u)
							{
								ok = false;
								break;
							}
							cp = (cp << 6) | (unsigned int)(cc & 0x3Fu);
						}
						if (ok && !((need == 2 && cp < 0x80u) || (need == 3 && cp < 0x800u) ||
							(need == 4 && cp < 0x10000u) || cp > 0x10FFFFu || (cp >= 0xD800u && cp <= 0xDFFFu)))
						{
							out.append(in, i, need);
							i += need;
							continue;
						}
					}
					/* Invalid UTF-8 byte: emit a valid JSON Latin-1 escape. */
					out += "\\u00";
					out.push_back(hex[(c >> 4) & 0x0Fu]);
					out.push_back(hex[c & 0x0Fu]);
					i++;
				}
			}
			out.push_back('"');
			return out;
		}

		std::string json_bool(bool v)
		{
			return v ? "true" : "false";
		}

		void append_indent(std::string &out, size_t depth)
		{
			size_t i;

			for (i = 0; i < depth; ++i) out += "  ";
		}

		std::string json_hex_u64(unsigned long long v)
		{
			char buf[32];

			std::snprintf(buf, sizeof(buf), "%016llx", v);
			return std::string(buf);
		}

		void append_tree_node_open(std::string &out, const CfileTree &tree, tree_node *node, size_t depth, bool indent_open)
		{
			const FileTreeMeta *m = CfileTree::meta_of(node);
			std::string rel = tree.relative_path_of(node);
			std::string path = tree.path_of(node);
			unsigned int flags = (m != nullptr) ? m->flags : 0;

			if (indent_open) append_indent(out, depth);
			out += "{\n";
			append_indent(out, depth + 1);
			out += "\"name\": " + json_quote(tree.name_of(node)) + ",\n";
			append_indent(out, depth + 1);
			out += "\"path\": " + json_quote(path) + ",\n";
			append_indent(out, depth + 1);
			out += "\"relative_path\": " + json_quote(rel) + ",\n";
			append_indent(out, depth + 1);
			if (m == nullptr)
			{
				out += "\"kind\": \"missing-metadata\",\n";
				append_indent(out, depth + 1);
				out += "\"type\": " + int_text(node->type) + ",\n";
				append_indent(out, depth + 1);
				out += "\"mode\": 0,\n";
				append_indent(out, depth + 1);
				out += "\"mode_octal\": \"0000\",\n";
				append_indent(out, depth + 1);
				out += "\"flags\": 0,\n";
				append_indent(out, depth + 1);
				out += "\"size\": 0,\n";
				append_indent(out, depth + 1);
				out += "\"blocks\": 0,\n";
				append_indent(out, depth + 1);
				out += "\"mtime\": 0,\n";
				append_indent(out, depth + 1);
				out += "\"mtime_nsec\": 0,\n";
				append_indent(out, depth + 1);
				out += "\"atime\": 0,\n";
				append_indent(out, depth + 1);
				out += "\"atime_nsec\": 0,\n";
				append_indent(out, depth + 1);
				out += "\"ctime\": 0,\n";
				append_indent(out, depth + 1);
				out += "\"ctime_nsec\": 0,\n";
				append_indent(out, depth + 1);
				out += "\"dev\": 0,\n";
				append_indent(out, depth + 1);
				out += "\"inode\": 0,\n";
				append_indent(out, depth + 1);
				out += "\"nlink\": 0,\n";
				append_indent(out, depth + 1);
				out += "\"uid\": 0,\n";
				append_indent(out, depth + 1);
				out += "\"gid\": 0,\n";
				append_indent(out, depth + 1);
				out += "\"windows_attributes\": 0,\n";
				append_indent(out, depth + 1);
				out += "\"link_target\": \"\",\n";
				append_indent(out, depth + 1);
				out += "\"hidden\": false,\n";
				append_indent(out, depth + 1);
				out += "\"readonly\": false,\n";
				append_indent(out, depth + 1);
				out += "\"executable\": false,\n";
				append_indent(out, depth + 1);
				out += "\"symlink\": false,\n";
				append_indent(out, depth + 1);
				out += "\"followed\": false,\n";
				append_indent(out, depth + 1);
				out += "\"error\": true,\n";
				append_indent(out, depth + 1);
				out += "\"cycle\": false,\n";
			}
			else
			{
				out += "\"kind\": " + json_quote(kind_name(m->kind)) + ",\n";
				append_indent(out, depth + 1);
				out += "\"type\": " + int_text((long long)m->kind) + ",\n";
				append_indent(out, depth + 1);
				out += "\"mode\": " + uint_text((unsigned long long)m->mode) + ",\n";
				append_indent(out, depth + 1);
				out += "\"mode_octal\": " + json_quote(mode_text(m->mode)) + ",\n";
				append_indent(out, depth + 1);
				out += "\"flags\": " + uint_text((unsigned long long)m->flags) + ",\n";
				append_indent(out, depth + 1);
				out += "\"size\": " + uint_text(m->size) + ",\n";
				append_indent(out, depth + 1);
				out += "\"blocks\": " + uint_text(m->blocks) + ",\n";
				append_indent(out, depth + 1);
				out += "\"mtime\": " + int_text(m->mtime_sec) + ",\n";
				append_indent(out, depth + 1);
				out += "\"mtime_nsec\": " + int_text(m->mtime_nsec) + ",\n";
				append_indent(out, depth + 1);
				out += "\"atime\": " + int_text(m->atime_sec) + ",\n";
				append_indent(out, depth + 1);
				out += "\"atime_nsec\": " + int_text(m->atime_nsec) + ",\n";
				append_indent(out, depth + 1);
				out += "\"ctime\": " + int_text(m->ctime_sec) + ",\n";
				append_indent(out, depth + 1);
				out += "\"ctime_nsec\": " + int_text(m->ctime_nsec) + ",\n";
				append_indent(out, depth + 1);
				out += "\"dev\": " + uint_text(m->dev) + ",\n";
				append_indent(out, depth + 1);
				out += "\"inode\": " + uint_text(m->ino) + ",\n";
				append_indent(out, depth + 1);
				out += "\"nlink\": " + uint_text(m->nlink) + ",\n";
				append_indent(out, depth + 1);
				out += "\"uid\": " + uint_text(m->uid) + ",\n";
				append_indent(out, depth + 1);
				out += "\"gid\": " + uint_text(m->gid) + ",\n";
				append_indent(out, depth + 1);
				out += "\"windows_attributes\": " + uint_text((unsigned long long)m->windows_attributes) + ",\n";
				append_indent(out, depth + 1);
				out += "\"link_target\": " + json_quote(m->symlink_target) + ",\n";
				append_indent(out, depth + 1);
				out += "\"hidden\": " + json_bool((flags & file_tree_flag_hidden) != 0) + ",\n";
				append_indent(out, depth + 1);
				out += "\"readonly\": " + json_bool((flags & file_tree_flag_readonly) != 0) + ",\n";
				append_indent(out, depth + 1);
				out += "\"executable\": " + json_bool((flags & file_tree_flag_executable) != 0) + ",\n";
				append_indent(out, depth + 1);
				out += "\"symlink\": " + json_bool((flags & file_tree_flag_symlink) != 0) + ",\n";
				append_indent(out, depth + 1);
				out += "\"followed\": " + json_bool((flags & file_tree_flag_followed) != 0) + ",\n";
				append_indent(out, depth + 1);
				out += "\"error\": " + json_bool((flags & file_tree_flag_error) != 0) + ",\n";
				append_indent(out, depth + 1);
				out += "\"cycle\": " + json_bool((flags & file_tree_flag_cycle) != 0) + ",\n";
			}
			append_indent(out, depth + 1);
			out += "\"children\": [";
		}

		void append_node_summary_json(std::string &out, const CfileTree &tree, tree_node *node, size_t depth)
		{
			const FileTreeMeta *m = CfileTree::meta_of(node);

			append_indent(out, depth);
			out += "{\"name\": " + json_quote(tree.name_of(node)) +
				", \"path\": " + json_quote(tree.path_of(node)) +
				", \"relative_path\": " + json_quote(tree.relative_path_of(node)) +
				", \"kind\": " + json_quote(kind_name(m != nullptr ? m->kind : FileTreeKind::unknown)) +
				", \"size\": " + uint_text(m != nullptr ? m->size : 0ULL) +
				", \"mode\": " + uint_text(m != nullptr ? (unsigned long long)m->mode : 0ULL) +
				", \"mtime\": " + int_text(m != nullptr ? m->mtime_sec : 0LL) +
				", \"link_target\": " + json_quote(m != nullptr ? m->symlink_target : std::string()) +
				"}";
		}
	}

	std::string CfileTree::render_tree(bool attrs) const
	{
		std::string out;
		tree_node *r = this->root();
		std::vector<std::pair<tree_node *, int> > stack;

		if (r == nullptr) return out;
		{
			const FileTreeMeta *m = meta_of(r);
			std::string line = this->root_path_;

			if (attrs)
			{
				line += "  [" + std::string("kind=") + kind_name(m != nullptr ? m->kind : FileTreeKind::unknown) +
					" size=" + uint_text(m != nullptr ? m->size : 0ULL) +
					" mode=" + mode_text(m != nullptr ? m->mode : 0U) +
					" mtime=" + int_text(m != nullptr ? m->mtime_sec : 0LL) +
					((m != nullptr && !m->symlink_target.empty()) ? (" target=" + m->symlink_target) : std::string()) + "]";
			}
			out += line;
			out.push_back('\n');
		}
		for (size_t i = r->sub_node_count(); i > 0; --i)
		{
			stack.push_back(std::make_pair(r->child(i - 1), 1));
		}
		while (!stack.empty())
		{
			std::pair<tree_node *, int> item = stack.back();
			tree_node *node = item.first;
			int depth = item.second;
			const FileTreeMeta *m;
			std::string line;
			int i;

			stack.pop_back();
			if (node == nullptr) continue;
			m = meta_of(node);
			line.assign((size_t)depth * 2, ' ');
			line += node->label;
			if (m != nullptr && (m->flags & file_tree_flag_symlink))
			{
				line.push_back('@');
			}
			else if (m != nullptr && m->kind == FileTreeKind::directory)
			{
				line.push_back('/');
			}
			if (attrs)
			{
				line += "  [kind=" + std::string(kind_name(m != nullptr ? m->kind : FileTreeKind::unknown)) +
					" size=" + uint_text(m != nullptr ? m->size : 0ULL) +
					" mode=" + mode_text(m != nullptr ? m->mode : 0U) +
					" mtime=" + int_text(m != nullptr ? m->mtime_sec : 0LL) +
					((m != nullptr && !m->symlink_target.empty()) ? (" target=" + m->symlink_target) : std::string()) + "]";
			}
			out += line;
			out.push_back('\n');
			for (i = (int)node->sub_node_count() - 1; i >= 0; --i)
			{
				stack.push_back(std::make_pair(node->child((size_t)i), depth + 1));
			}
		}
		return out;
	}

	std::string CfileTree::to_json() const
	{
		std::string out;
		tree_node *r = this->root();
		unsigned long long hash = 0;
		bool has_hash = (r != nullptr) ? this->snapshot_hash(hash) : false;

		out += "{\n";
		out += "  \"root\": " + json_quote(this->root_path_) + ",\n";
		out += "  \"options\": {\n";
		out += "    \"max_depth\": " + ((this->options_.max_depth == FILE_TREE_DEFAULT_MAX_DEPTH) ? std::string("null") : uint_text((unsigned long long)this->options_.max_depth)) + ",\n";
		out += "    \"max_entries\": " + uint_text((unsigned long long)this->options_.max_entries) + ",\n";
		out += "    \"follow_symlinks\": " + json_bool(this->options_.follow_symlinks) + ",\n";
		out += "    \"include_hidden\": " + json_bool(this->options_.include_hidden) + ",\n";
		out += "    \"sort\": " + json_quote(this->options_.sort == FileTreeSort::size ? "size" : (this->options_.sort == FileTreeSort::mtime ? "mtime" : (this->options_.sort == FileTreeSort::none ? "none" : "name"))) + "\n";
		out += "  },\n";
		out += "  \"stats\": {\n";
		out += "    \"entries\": " + uint_text((unsigned long long)this->stats_.entries) + ",\n";
		out += "    \"files\": " + uint_text((unsigned long long)this->stats_.files) + ",\n";
		out += "    \"directories\": " + uint_text((unsigned long long)this->stats_.directories) + ",\n";
		out += "    \"symlinks\": " + uint_text((unsigned long long)this->stats_.symlinks) + ",\n";
		out += "    \"others\": " + uint_text((unsigned long long)this->stats_.others) + ",\n";
		out += "    \"bytes\": " + uint_text(this->stats_.total_bytes) + ",\n";
		out += "    \"blocks\": " + uint_text(this->stats_.total_blocks) + ",\n";
		out += "    \"max_depth\": " + uint_text((unsigned long long)this->stats_.max_depth) + ",\n";
		out += "    \"errors\": " + uint_text((unsigned long long)this->stats_.errors) + ",\n";
		out += "    \"truncated\": " + json_bool(this->stats_.truncated) + ",\n";
		out += "    \"bytes_saturated\": " + json_bool(this->stats_.bytes_saturated) + "\n";
		out += "  },\n";
		out += "  \"hash\": " + (has_hash ? json_quote(json_hex_u64(hash)) : std::string("null")) + ",\n";
		out += "  \"errors\": [";
		for (size_t i = 0; i < this->errors_.size(); ++i)
		{
			if (i != 0) out += ",";
			out += "\n    {";
			out += "\"path\": " + json_quote(this->errors_[i].path) +
				", \"operation\": " + json_quote(this->errors_[i].operation) +
				", \"code\": " + int_text((long long)this->errors_[i].code) +
				", \"text\": " + json_quote(this->errors_[i].text()) + "}";
		}
		if (!this->errors_.empty()) out += "\n  ";
		out += "],\n";
		out += "  \"tree\": ";
		if (r == nullptr)
		{
			out += "null\n";
		}
		else
		{
			struct JFrame
			{
				tree_node *node;
				size_t next;
				size_t depth;
			};
			std::vector<JFrame> stack;

			append_tree_node_open(out, *this, r, 1, false);
			{
				JFrame root_frame;

				root_frame.node = r;
				root_frame.next = 0;
				root_frame.depth = 1;
				stack.push_back(root_frame);
			}
			while (!stack.empty())
			{
				JFrame &fr = stack.back();

				if (fr.next < fr.node->sub_node_count())
				{
					tree_node *child = fr.node->child(fr.next);
					size_t child_depth = fr.depth + 1;

					if (fr.next != 0) out += ",";
					out += "\n";
					fr.next++;
					append_tree_node_open(out, *this, child, child_depth, true);
					{
						JFrame cf;

						cf.node = child;
						cf.next = 0;
						cf.depth = child_depth;
						stack.push_back(cf);
					}
				}
				else
				{
					size_t d = fr.depth;

					stack.pop_back();
					out += "\n";
					append_indent(out, d);
					out += "]";
					append_indent(out, d);
					out += "}";
					if (stack.empty()) out += "\n";
				}
			}
		}
		out += "}\n";
		return out;
	}

	std::string CfileTree::render_stats(bool json) const
	{
		unsigned long long hash = 0;
		bool has_hash = this->snapshot_hash(hash);

		if (json)
		{
			std::string out = "{";

			out += "\"root\": " + json_quote(this->root_path_);
			out += ", \"entries\": " + uint_text((unsigned long long)this->stats_.entries);
			out += ", \"files\": " + uint_text((unsigned long long)this->stats_.files);
			out += ", \"directories\": " + uint_text((unsigned long long)this->stats_.directories);
			out += ", \"symlinks\": " + uint_text((unsigned long long)this->stats_.symlinks);
			out += ", \"others\": " + uint_text((unsigned long long)this->stats_.others);
			out += ", \"bytes\": " + uint_text(this->stats_.total_bytes);
			out += ", \"blocks\": " + uint_text(this->stats_.total_blocks);
			out += ", \"max_depth\": " + uint_text((unsigned long long)this->stats_.max_depth);
			out += ", \"errors\": " + uint_text((unsigned long long)this->stats_.errors);
			out += ", \"truncated\": " + json_bool(this->stats_.truncated);
			out += ", \"bytes_saturated\": " + json_bool(this->stats_.bytes_saturated);
			out += ", \"hash\": " + (has_hash ? json_quote(json_hex_u64(hash)) : std::string("null"));
			out += "}\n";
			return out;
		}
		{
			std::string out;

			out += "root=" + this->root_path_ + "\n";
			out += "entries=" + uint_text((unsigned long long)this->stats_.entries) + "\n";
			out += "files=" + uint_text((unsigned long long)this->stats_.files) + "\n";
			out += "directories=" + uint_text((unsigned long long)this->stats_.directories) + "\n";
			out += "symlinks=" + uint_text((unsigned long long)this->stats_.symlinks) + "\n";
			out += "others=" + uint_text((unsigned long long)this->stats_.others) + "\n";
			out += "bytes=" + uint_text(this->stats_.total_bytes) + "\n";
			out += "blocks=" + uint_text(this->stats_.total_blocks) + "\n";
			out += "max_depth=" + uint_text((unsigned long long)this->stats_.max_depth) + "\n";
			out += "errors=" + uint_text((unsigned long long)this->stats_.errors) + "\n";
			out += "truncated=" + std::string(this->stats_.truncated ? "1" : "0") + "\n";
			out += "hash=" + (has_hash ? json_hex_u64(hash) : std::string()) + "\n";
			return out;
		}
	}

	namespace {

		void set_err(std::string *err_out, const std::string &message)
		{
			if (err_out != nullptr) *err_out = message;
		}

		std::string os_error(const std::string &action, const std::string &path, int code)
		{
			std::string detail = error_text_for_code(code);

			return action + " '" + path + "'" + (detail.empty() ? std::string() : (": " + detail));
		}

		bool root_is_real_dir(const CfileTree &tree, std::string &error)
		{
			tree_node *r = tree.root();
			const FileTreeMeta *m;

			if (!tree.built() || r == nullptr)
			{
				error = "tree is not built";
				return false;
			}
			m = CfileTree::meta_of(r);
			if (m == nullptr || m->kind != FileTreeKind::directory || (m->flags & file_tree_flag_symlink))
			{
				error = "operation requires the root to be a real directory (not a symlink)";
				return false;
			}
			return true;
		}

		tree_node *find_child_by_name(tree_node *parent, const std::string &name)
		{
			size_t i;

			if (parent == nullptr) return nullptr;
			for (i = 0; i < parent->sub_node_count(); ++i)
			{
				tree_node *child = parent->child(i);

				if (child != nullptr && child->label == name) return child;
			}
			return nullptr;
		}

#if WINDOWS_OS
		bool remove_tree_windows(const std::string &path, bool recursive, int depth, std::string &error)
		{
			DWORD attrs;
			bool is_dir;
			bool is_reparse;

			if (depth > FILE_TREE_HARD_DEPTH_MAX)
			{
				error = "directory depth limit reached while removing";
				return false;
			}
			attrs = GetFileAttributesA(path.c_str());
			if (attrs == INVALID_FILE_ATTRIBUTES)
			{
				error = os_error("cannot access", path, (int)GetLastError());
				return false;
			}
			is_dir = (attrs & FILE_ATTRIBUTE_DIRECTORY) ? true : false;
			is_reparse = (attrs & FILE_ATTRIBUTE_REPARSE_POINT) ? true : false;
			if (!is_dir || is_reparse)
			{
				if (is_dir)
				{
					if (!RemoveDirectoryA(path.c_str()))
					{
						error = os_error("cannot remove", path, (int)GetLastError());
						return false;
					}
				}
				else if (!DeleteFileA(path.c_str()))
				{
					error = os_error("cannot remove", path, (int)GetLastError());
					return false;
				}
				return true;
			}
			if (!recursive)
			{
				if (!RemoveDirectoryA(path.c_str()))
				{
					error = os_error("cannot remove", path, (int)GetLastError());
					return false;
				}
				return true;
			}
			{
				std::string pattern = join_path(path, "*");
				WIN32_FIND_DATAA data;
				HANDLE h = FindFirstFileA(pattern.c_str(), &data);
				bool first = true;

				if (h != INVALID_HANDLE_VALUE)
				{
					for (;;)
					{
						std::string name;
						std::string child;

						if (first)
						{
							first = false;
						}
						else if (!FindNextFileA(h, &data))
						{
							DWORD rc = GetLastError();

							if (rc != ERROR_NO_MORE_FILES)
							{
								error = os_error("cannot read directory", path, (int)rc);
								FindClose(h);
								return false;
							}
							break;
						}
						name.assign(data.cFileName);
						if (is_dot_or_dotdot(name)) continue;
						child = join_path(path, name);
						if (!remove_tree_windows(child, true, depth + 1, error))
						{
							FindClose(h);
							return false;
						}
					}
					FindClose(h);
				}
				else
				{
					DWORD rc = GetLastError();

					if (rc != ERROR_FILE_NOT_FOUND)
					{
						error = os_error("cannot read directory", path, (int)rc);
						return false;
					}
				}
			}
			if (!RemoveDirectoryA(path.c_str()))
			{
				error = os_error("cannot remove", path, (int)GetLastError());
				return false;
			}
			return true;
		}
#else
		int open_root_dir_posix(const std::string &root, std::string &error)
		{
			int fd = ::open(root.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);

			if (fd < 0) error = os_error("cannot open root directory", root, errno);
			return fd;
		}

		//Open parts[0..count) relative to root using openat(O_NOFOLLOW|O_DIRECTORY)
		//at every component. With create=true, missing components are created with
		//mkdirat as the walk advances; existing non-directory/symlink components
		//fail instead of being followed.
		int open_rel_dir_posix(const std::string &root, const std::vector<std::string> &parts,
			size_t count, bool create, std::string &error)
		{
			int fd = open_root_dir_posix(root, error);
			size_t i;

			if (fd < 0) return -1;
			for (i = 0; i < count; ++i)
			{
				int next = ::openat(fd, parts[i].c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);

				if (next < 0 && create && errno == ENOENT)
				{
					if (::mkdirat(fd, parts[i].c_str(), 0755) != 0 && errno != EEXIST)
					{
						int code = errno;

						::close(fd);
						error = os_error("cannot create directory", join_relative(parts, i + 1), code);
						return -1;
					}
					next = ::openat(fd, parts[i].c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
				}
				if (next < 0)
				{
					int code = errno;

					::close(fd);
					error = os_error("cannot open directory", join_relative(parts, i + 1), code);
					return -1;
				}
				::close(fd);
				fd = next;
			}
			return fd;
		}

		//Remove one directory entry relative to parent_fd. Never follows symlinks:
		//the final entry is inspected with fstatat(AT_SYMLINK_NOFOLLOW); recursion
		//opens subdirectories with openat(O_NOFOLLOW|O_DIRECTORY). Each recursion
		//level keeps one directory fd (a very deep tree is bounded by the process
		//descriptor limit; EMFILE is reported as an error).
		bool remove_tree_at_posix(int parent_fd, const std::string &name, const std::string &display,
			bool recursive, int depth, std::string &error)
		{
			struct stat st;

			if (::fstatat(parent_fd, name.c_str(), &st, AT_SYMLINK_NOFOLLOW) != 0)
			{
				error = os_error("cannot access", display, errno);
				return false;
			}
			if (S_ISDIR(st.st_mode))
			{
				DIR *d;
				int dfd;
				std::vector<std::string> names;
				size_t i;

				if (!recursive)
				{
					if (::unlinkat(parent_fd, name.c_str(), AT_REMOVEDIR) != 0)
					{
						error = os_error("cannot remove", display, errno);
						return false;
					}
					return true;
				}
				if (depth > FILE_TREE_HARD_DEPTH_MAX)
				{
					error = "directory depth limit reached while removing: " + display;
					return false;
				}
				dfd = ::openat(parent_fd, name.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
				if (dfd < 0)
				{
					error = os_error("cannot open directory", display, errno);
					return false;
				}
				d = ::fdopendir(dfd);
				if (d == nullptr)
				{
					int code = errno;

					::close(dfd);
					error = os_error("cannot read directory", display, code);
					return false;
				}
				for (;;)
				{
					struct dirent *e;
					std::string child;

					errno = 0;
					e = ::readdir(d);
					if (e == nullptr)
					{
						if (errno != 0)
						{
							error = os_error("cannot read directory", display, errno);
							::closedir(d);
							return false;
						}
						break;
					}
					child.assign(e->d_name);
					if (is_dot_or_dotdot(child)) continue;
					names.push_back(child);
				}
				for (i = 0; i < names.size(); ++i)
				{
					if (!remove_tree_at_posix(::dirfd(d), names[i], join_path(display, names[i]),
						true, depth + 1, error))
					{
						::closedir(d);
						return false;
					}
				}
				::closedir(d);
				if (::unlinkat(parent_fd, name.c_str(), AT_REMOVEDIR) != 0)
				{
					error = os_error("cannot remove", display, errno);
					return false;
				}
				return true;
			}
			if (::unlinkat(parent_fd, name.c_str(), 0) != 0)
			{
				error = os_error("cannot remove", display, errno);
				return false;
			}
			return true;
		}

		bool rename_noreplace_posix(int src_parent, const std::string &src_name,
			int dst_parent, const std::string &dst_name, const std::string &display_src,
			const std::string &display_dst, std::string &error)
		{
#if LINUX_OS
			{
				long rc;
				unsigned int flags = 1u;//RENAME_NOREPLACE

				rc = ::syscall(SYS_renameat2, src_parent, src_name.c_str(), dst_parent,
					dst_name.c_str(), flags);
				if (rc == 0) return true;
				{
					int code = errno;

					if (code != ENOSYS && code != EINVAL)
					{
						if (code == EEXIST) error = "destination already exists: " + display_dst;
						else error = os_error("cannot rename", display_src, code);
						return false;
					}
				}
			}
#endif
			{
				struct stat st;

				if (::fstatat(dst_parent, dst_name.c_str(), &st, AT_SYMLINK_NOFOLLOW) == 0)
				{
					error = "destination already exists: " + display_dst;
					return false;
				}
				if (errno != ENOENT)
				{
					error = os_error("cannot access", display_dst, errno);
					return false;
				}
				if (::renameat(src_parent, src_name.c_str(), dst_parent, dst_name.c_str()) != 0)
				{
					error = os_error("cannot rename", display_src, errno);
					return false;
				}
				return true;
			}
		}
#endif

		bool path_exists_lstat(const std::string &path, int &code)
		{
#if WINDOWS_OS
			DWORD attrs = GetFileAttributesA(path.c_str());

			if (attrs == INVALID_FILE_ATTRIBUTES)
			{
				code = (int)GetLastError();
				return false;
			}
			code = 0;
			return true;
#else
			struct stat st;

			if (::lstat(path.c_str(), &st) != 0)
			{
				code = errno;
				return false;
			}
			code = 0;
			return true;
#endif
		}
	}

	int CfileTree::make_directory(const std::string &rel_path, bool parents, std::string *err_out)
	{
		std::vector<std::string> parts;
		tree_node *cur;
		size_t i;
		size_t start;
		std::string path;
		std::string diag;

		if (!root_is_real_dir(*this, diag))
		{
			set_err(err_out, diag);
			return -1;
		}
		if (rel_path.empty() || path_is_absolute(rel_path) || !split_relative(rel_path, parts) || parts.empty())
		{
			set_err(err_out, "invalid relative path");
			return -1;
		}
		cur = this->root();
		for (i = 0; i < parts.size(); ++i)
		{
			tree_node *next = find_child_by_name(cur, parts[i]);
			const FileTreeMeta *m;

			if (next == nullptr) break;
			m = meta_of(next);
			if (m == nullptr || m->kind != FileTreeKind::directory || (m->flags & file_tree_flag_symlink))
			{
				set_err(err_out, "path component exists and is not a real directory: " +
					join_relative(parts, i + 1));
				return -1;
			}
			cur = next;
		}
		if (i == parts.size())
		{
			if (!parents)
			{
				set_err(err_out, "directory already exists: " + join_relative(parts, parts.size()));
				return -1;
			}
			return 0;
		}
		if (!parents && i + 1 != parts.size())
		{
			set_err(err_out, "parent directory does not exist: " + join_relative(parts, i + 1));
			return -1;
		}
		path = (i == 0) ? this->root_path_ : this->path_of(cur);
		start = i;
#if WINDOWS_OS
		for (i = start; i < parts.size(); ++i)
		{
			int code = 0;
			bool ok;

			path = join_path(path, parts[i]);
			ok = CreateDirectoryA(path.c_str(), nullptr) ? true : false;
			if (!ok) code = (int)GetLastError();
			if (!ok && (code == ERROR_ALREADY_EXISTS || code == ERROR_FILE_EXISTS))
			{
				DWORD attrs = GetFileAttributesA(path.c_str());

				if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) &&
					!(attrs & FILE_ATTRIBUTE_REPARSE_POINT))
				{
					ok = true;
				}
			}
			if (!ok)
			{
				set_err(err_out, os_error("cannot create directory", path, code));
				return -1;
			}
		}
#else
		{
			int pfd = open_rel_dir_posix(this->root_path_, parts, start, false, diag);
			int code;

			if (pfd < 0)
			{
				set_err(err_out, diag);
				return -1;
			}
			for (i = start; i < parts.size(); ++i)
			{
				int next = -1;

				if (::mkdirat(pfd, parts[i].c_str(), 0755) != 0)
				{
					code = errno;
					if (code != EEXIST)
					{
						::close(pfd);
						(void)this->rebuild();
						set_err(err_out, os_error("cannot create directory", join_relative(parts, i + 1), code));
						return -1;
					}
				}
				next = ::openat(pfd, parts[i].c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
				if (next < 0)
				{
					code = errno;
					::close(pfd);
					(void)this->rebuild();
					set_err(err_out, os_error("cannot open directory", join_relative(parts, i + 1), code));
					return -1;
				}
				if (i + 1 < parts.size())
				{
					::close(pfd);
					pfd = next;
				}
				else
				{
					::close(next);
				}
			}
			::close(pfd);
		}
#endif
		if (this->rebuild() != 0)
		{
			set_err(err_out, "directory created but tree refresh failed: " + this->root_path_);
			return -1;
		}
		return 0;
	}

	int CfileTree::touch_file(const std::string &rel_path, std::string *err_out)
	{
		std::vector<std::string> parts;
		tree_node *parent;
		std::string leaf;
		std::string parent_path;
		std::string diag;
		std::string path;

		if (!root_is_real_dir(*this, diag))
		{
			set_err(err_out, diag);
			return -1;
		}
		if (!resolve_parent(*this, rel_path, parts, parent, leaf, parent_path, diag))
		{
			set_err(err_out, diag);
			return -1;
		}
		{
			tree_node *existing = find_child_by_name(parent, leaf);
			const FileTreeMeta *m;

			if (existing != nullptr)
			{
				m = meta_of(existing);
				if (m == nullptr || m->kind != FileTreeKind::regular ||
					(m->flags & (file_tree_flag_symlink | file_tree_flag_reparse)))
				{
					set_err(err_out, "refusing to touch a non-regular entry: " + rel_path);
					return -1;
				}
			}
		}
		path = join_path(parent_path, leaf);
#if WINDOWS_OS
		{
			DWORD attrs = GetFileAttributesA(path.c_str());
			FILETIME now;
			HANDLE h;

			if (attrs != INVALID_FILE_ATTRIBUTES &&
				(attrs & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
			{
				set_err(err_out, "refusing to touch a directory or reparse point: " + path);
				return -1;
			}
			h = CreateFileA(path.c_str(), FILE_WRITE_ATTRIBUTES,
				FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
				nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
			if (h == INVALID_HANDLE_VALUE)
			{
				set_err(err_out, os_error("cannot touch", path, (int)GetLastError()));
				return -1;
			}
			GetSystemTimeAsFileTime(&now);
			if (!SetFileTime(h, nullptr, &now, &now))
			{
				int code = (int)GetLastError();

				CloseHandle(h);
				set_err(err_out, os_error("cannot set file time", path, code));
				return -1;
			}
			CloseHandle(h);
		}
#else
		{
			int pfd = open_rel_dir_posix(this->root_path_, parts, parts.size() - 1, false, diag);
			struct stat st;
			int code;

			if (pfd < 0)
			{
				set_err(err_out, diag);
				return -1;
			}
			if (::fstatat(pfd, leaf.c_str(), &st, AT_SYMLINK_NOFOLLOW) == 0)
			{
				if (S_ISLNK(st.st_mode) || !S_ISREG(st.st_mode))
				{
					::close(pfd);
					set_err(err_out, "refusing to touch a non-regular entry: " + rel_path);
					return -1;
				}
				if (::utimensat(pfd, leaf.c_str(), nullptr, AT_SYMLINK_NOFOLLOW) != 0)
				{
					code = errno;
					::close(pfd);
					set_err(err_out, os_error("cannot set file time", path, code));
					return -1;
				}
				::close(pfd);
			}
			else if (errno == ENOENT)
			{
				int fd = ::openat(pfd, leaf.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);

				if (fd < 0)
				{
					code = errno;
					::close(pfd);
					set_err(err_out, os_error("cannot touch", path, code));
					return -1;
				}
				if (::futimens(fd, nullptr) != 0)
				{
					code = errno;
					::close(fd);
					::close(pfd);
					(void)this->rebuild();
					set_err(err_out, os_error("cannot set file time", path, code));
					return -1;
				}
				::close(fd);
				::close(pfd);
			}
			else
			{
				code = errno;
				::close(pfd);
				set_err(err_out, os_error("cannot access", path, code));
				return -1;
			}
		}
#endif
		if (this->rebuild() != 0)
		{
			set_err(err_out, "file touched but tree refresh failed: " + this->root_path_);
			return -1;
		}
		return 0;
	}

	int CfileTree::remove_path(const std::string &rel_path, bool recursive, std::string *err_out)
	{
		std::vector<std::string> parts;
		tree_node *node = nullptr;
		std::string diag;
		std::string path;

		if (!root_is_real_dir(*this, diag))
		{
			set_err(err_out, diag);
			return -1;
		}
		if (!resolve_existing(*this, rel_path, parts, node, diag))
		{
			set_err(err_out, diag);
			return -1;
		}
		if (node == this->root())
		{
			set_err(err_out, "refusing to remove the tree root");
			return -1;
		}
		path = this->path_of(node);
#if WINDOWS_OS
		if (!remove_tree_windows(path, recursive, 0, diag))
		{
			std::string message = diag;

			(void)this->rebuild();
			set_err(err_out, message);
			return -1;
		}
#else
		{
			int pfd = open_rel_dir_posix(this->root_path_, parts, parts.size() - 1, false, diag);
			bool ok;

			if (pfd < 0)
			{
				set_err(err_out, diag);
				return -1;
			}
			ok = remove_tree_at_posix(pfd, parts[parts.size() - 1], path, recursive, 0, diag);
			::close(pfd);
			if (!ok)
			{
				std::string message = diag;

				(void)this->rebuild();
				set_err(err_out, message);
				return -1;
			}
		}
#endif
		if (this->rebuild() != 0)
		{
			set_err(err_out, "path removed but tree refresh failed: " + this->root_path_);
			return -1;
		}
		return 0;
	}

	int CfileTree::rename_path(const std::string &rel_path, const std::string &new_path, std::string *err_out)
	{
		std::vector<std::string> parts;
		std::vector<std::string> new_parts;
		tree_node *node = nullptr;
		tree_node *target_parent = nullptr;
		std::string diag;
		std::string old_full;
		std::string target_parent_path;
		std::string target_leaf;
		std::string target_path;
		size_t i;

		if (!root_is_real_dir(*this, diag))
		{
			set_err(err_out, diag);
			return -1;
		}
		if (!resolve_existing(*this, rel_path, parts, node, diag))
		{
			set_err(err_out, diag);
			return -1;
		}
		if (node == this->root())
		{
			set_err(err_out, "refusing to rename the tree root");
			return -1;
		}
		if (new_path.empty() || path_is_absolute(new_path) || !split_relative(new_path, new_parts) || new_parts.empty())
		{
			set_err(err_out, "invalid destination path");
			return -1;
		}
		if (!resolve_parent(*this, new_path, new_parts, target_parent, target_leaf, target_parent_path, diag))
		{
			set_err(err_out, diag);
			return -1;
		}
		old_full = this->path_of(node);
		target_path = join_path(target_parent_path, target_leaf);
		if (old_full == target_path)
		{
			set_err(err_out, "source and destination are identical");
			return -1;
		}
		{
			std::vector<std::string> src_parts;
			std::vector<std::string> dst_parts;

			if (split_relative(this->relative_path_of(node), src_parts) &&
				split_relative(target_path.empty() ? std::string() : new_path, dst_parts) &&
				dst_parts.size() > src_parts.size())
			{
				bool prefix = true;

				for (i = 0; i < src_parts.size(); ++i)
				{
					if (src_parts[i] != dst_parts[i])
					{
						prefix = false;
						break;
					}
				}
				if (prefix)
				{
					set_err(err_out, "cannot move a directory into its own subtree");
					return -1;
				}
			}
		}
		if (find_child_by_name(target_parent, target_leaf) != nullptr)
		{
			set_err(err_out, "destination already exists: " + new_path);
			return -1;
		}
		{
			int code = 0;

			if (path_exists_lstat(target_path, code))
			{
				set_err(err_out, "destination already exists: " + target_path);
				return -1;
			}
		}
#if WINDOWS_OS
		if (!MoveFileExA(old_full.c_str(), target_path.c_str(), 0))
		{
			set_err(err_out, os_error("cannot rename", old_full, (int)GetLastError()));
			return -1;
		}
#else
		{
			int spfd = open_rel_dir_posix(this->root_path_, parts, parts.size() - 1, false, diag);
			int tpfd;
			struct stat st;
			int code;

			if (spfd < 0)
			{
				set_err(err_out, diag);
				return -1;
			}
			tpfd = open_rel_dir_posix(this->root_path_, new_parts, new_parts.size() - 1, false, diag);
			if (tpfd < 0)
			{
				::close(spfd);
				set_err(err_out, diag);
				return -1;
			}
			if (::fstatat(spfd, parts[parts.size() - 1].c_str(), &st, AT_SYMLINK_NOFOLLOW) != 0)
			{
				code = errno;
				::close(spfd);
				::close(tpfd);
				set_err(err_out, os_error("cannot access", old_full, code));
				return -1;
			}
			if (::fstatat(tpfd, new_parts[new_parts.size() - 1].c_str(), &st, AT_SYMLINK_NOFOLLOW) == 0)
			{
				::close(spfd);
				::close(tpfd);
				set_err(err_out, "destination already exists: " + target_path);
				return -1;
			}
			code = errno;
			if (code != ENOENT)
			{
				::close(spfd);
				::close(tpfd);
				set_err(err_out, os_error("cannot access", target_path, code));
				return -1;
			}
			if (!rename_noreplace_posix(spfd, parts[parts.size() - 1], tpfd, new_parts[new_parts.size() - 1],
				old_full, target_path, diag))
			{
				::close(spfd);
				::close(tpfd);
				set_err(err_out, diag);
				return -1;
			}
			::close(spfd);
			::close(tpfd);
		}
#endif
		if (this->rebuild() != 0)
		{
			set_err(err_out, "path renamed but tree refresh failed: " + this->root_path_);
			return -1;
		}
		return 0;
	}

	int CfileTree::chmod_path(const std::string &rel_path, unsigned int mode, std::string *err_out)
	{
		std::vector<std::string> parts;
		tree_node *node = nullptr;
		const FileTreeMeta *m;
		std::string diag;
		std::string path;

		if (mode > 07777u)
		{
			set_err(err_out, "mode must be octal 0..07777");
			return -1;
		}
		if (!root_is_real_dir(*this, diag))
		{
			set_err(err_out, diag);
			return -1;
		}
		if (!resolve_existing(*this, rel_path, parts, node, diag))
		{
			set_err(err_out, diag);
			return -1;
		}
		if (node == this->root())
		{
			set_err(err_out, "refusing to chmod the tree root");
			return -1;
		}
		m = meta_of(node);
		if (m == nullptr || (m->flags & (file_tree_flag_symlink | file_tree_flag_reparse)))
		{
			set_err(err_out, "refusing to chmod a symlink/reparse point: " + rel_path);
			return -1;
		}
		path = this->path_of(node);
#if WINDOWS_OS
		{
			DWORD attrs = GetFileAttributesA(path.c_str());

			if (attrs == INVALID_FILE_ATTRIBUTES)
			{
				set_err(err_out, os_error("cannot access", path, (int)GetLastError()));
				return -1;
			}
			if (mode & 0200u) attrs &= ~FILE_ATTRIBUTE_READONLY;
			else attrs |= FILE_ATTRIBUTE_READONLY;
			if (!SetFileAttributesA(path.c_str(), attrs))
			{
				set_err(err_out, os_error("cannot chmod", path, (int)GetLastError()));
				return -1;
			}
		}
#else
		{
			int pfd = open_rel_dir_posix(this->root_path_, parts, parts.size() - 1, false, diag);
			int fd;
			int code;

			if (pfd < 0)
			{
				set_err(err_out, diag);
				return -1;
			}
			fd = ::openat(pfd, parts[parts.size() - 1].c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
			if (fd >= 0)
			{
				if (::fchmod(fd, (mode_t)mode) != 0)
				{
					code = errno;
					::close(fd);
					::close(pfd);
					set_err(err_out, os_error("cannot chmod", path, code));
					return -1;
				}
				::close(fd);
				::close(pfd);
			}
			else
			{
				struct stat st;

				code = errno;
				if (code == ELOOP)
				{
					::close(pfd);
					set_err(err_out, "refusing to chmod a symlink: " + rel_path);
					return -1;
				}
				if (::fstatat(pfd, parts[parts.size() - 1].c_str(), &st, AT_SYMLINK_NOFOLLOW) != 0)
				{
					code = errno;
					::close(pfd);
					set_err(err_out, os_error("cannot access", path, code));
					return -1;
				}
				if (S_ISLNK(st.st_mode))
				{
					::close(pfd);
					set_err(err_out, "refusing to chmod a symlink: " + rel_path);
					return -1;
				}
				if (::fchmodat(pfd, parts[parts.size() - 1].c_str(), (mode_t)mode, 0) != 0)
				{
					code = errno;
					::close(pfd);
					set_err(err_out, os_error("cannot chmod", path, code));
					return -1;
				}
				::close(pfd);
			}
		}
#endif
		if (this->rebuild() != 0)
		{
			set_err(err_out, "mode changed but tree refresh failed: " + this->root_path_);
			return -1;
		}
		return 0;
	}

	int CfileTree::set_times_path(const std::string &rel_path, long long mtime, std::string *err_out)
	{
		std::vector<std::string> parts;
		tree_node *node = nullptr;
		const FileTreeMeta *m;
		std::string diag;
		std::string path;

		if (mtime < 0 || mtime > 253402300799LL)
		{
			set_err(err_out, "time out of range 0..253402300799");
			return -1;
		}
		if (!root_is_real_dir(*this, diag))
		{
			set_err(err_out, diag);
			return -1;
		}
		if (!resolve_existing(*this, rel_path, parts, node, diag))
		{
			set_err(err_out, diag);
			return -1;
		}
		if (node == this->root())
		{
			set_err(err_out, "refusing to set times on the tree root");
			return -1;
		}
		m = meta_of(node);
		if (m == nullptr || (m->flags & (file_tree_flag_symlink | file_tree_flag_reparse)))
		{
			set_err(err_out, "refusing to set times on a symlink/reparse point: " + rel_path);
			return -1;
		}
		path = this->path_of(node);
#if WINDOWS_OS
		{
			unsigned long long ticks = ((unsigned long long)mtime + 11644473600ULL) * 10000000ULL;
			FILETIME ft;
			HANDLE h;

			ft.dwLowDateTime = (DWORD)(ticks & 0xFFFFFFFFULL);
			ft.dwHighDateTime = (DWORD)(ticks >> 32);
			h = CreateFileA(path.c_str(), FILE_WRITE_ATTRIBUTES,
				FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
				nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
			if (h == INVALID_HANDLE_VALUE)
			{
				set_err(err_out, os_error("cannot open", path, (int)GetLastError()));
				return -1;
			}
			if (!SetFileTime(h, nullptr, nullptr, &ft))
			{
				int code = (int)GetLastError();

				CloseHandle(h);
				set_err(err_out, os_error("cannot set file time", path, code));
				return -1;
			}
			CloseHandle(h);
		}
#else
		{
			int pfd = open_rel_dir_posix(this->root_path_, parts, parts.size() - 1, false, diag);
			struct stat st;
			struct timespec ts[2];
			int code;

			if (pfd < 0)
			{
				set_err(err_out, diag);
				return -1;
			}
			if (::fstatat(pfd, parts[parts.size() - 1].c_str(), &st, AT_SYMLINK_NOFOLLOW) != 0)
			{
				code = errno;
				::close(pfd);
				set_err(err_out, os_error("cannot access", path, code));
				return -1;
			}
			if (S_ISLNK(st.st_mode))
			{
				::close(pfd);
				set_err(err_out, "refusing to set times on a symlink: " + rel_path);
				return -1;
			}
			ts[0].tv_sec = 0;
			ts[0].tv_nsec = UTIME_OMIT;
			ts[1].tv_sec = (time_t)mtime;
			ts[1].tv_nsec = 0;
			if (::utimensat(pfd, parts[parts.size() - 1].c_str(), ts, AT_SYMLINK_NOFOLLOW) != 0)
			{
				code = errno;
				::close(pfd);
				set_err(err_out, os_error("cannot set file time", path, code));
				return -1;
			}
			::close(pfd);
		}
#endif
		if (this->rebuild() != 0)
		{
			set_err(err_out, "time changed but tree refresh failed: " + this->root_path_);
			return -1;
		}
		return 0;
	}

	namespace {

		enum CliOptionBit
		{
			cli_opt_depth = 1u << 0,
			cli_opt_limit = 1u << 1,
			cli_opt_follow = 1u << 2,
			cli_opt_no_hidden = 1u << 3,
			cli_opt_attrs = 1u << 4,
			cli_opt_json = 1u << 5,
			cli_opt_sort = 1u << 6,
			cli_opt_help = 1u << 7,
			cli_opt_live = 1u << 8,
			cli_opt_type = 1u << 9,
			cli_opt_min_size = 1u << 10,
			cli_opt_max_size = 1u << 11,
			cli_opt_ignore_case = 1u << 12,
			cli_opt_recursive = 1u << 13,
			cli_opt_parents = 1u << 14
		};

		struct CliParsed
		{
			FileTreeOptions build;
			bool attrs;
			bool json;
			bool help;
			bool live;
			bool recursive;
			bool parents;
			bool ignore_case;
			bool filter_kind;
			bool has_min_size;
			bool has_max_size;
			FileTreeKind kind;
			unsigned long long min_size;
			unsigned long long max_size;
			unsigned int used;
			std::vector<std::string> pos;

			CliParsed()
				: attrs(false), json(false), help(false), live(false), recursive(false), parents(false),
				  ignore_case(false), filter_kind(false), has_min_size(false), has_max_size(false),
				  kind(FileTreeKind::unknown), min_size(0), max_size(0), used(0), pos()
			{
			}
		};

		bool parse_u64_decimal(const std::string &text, unsigned long long &out)
		{
			char *end = nullptr;
			unsigned long long value;
			size_t i;

			if (text.empty()) return false;
			for (i = 0; i < text.size(); ++i)
			{
				if (text[i] < '0' || text[i] > '9') return false;
			}
			errno = 0;
			value = std::strtoull(text.c_str(), &end, 10);
			if (errno == ERANGE || end == text.c_str() || *end != '\0') return false;
			out = value;
			return true;
		}

		bool parse_kind_name(const std::string &text, FileTreeKind &kind)
		{
			if (text == "f" || text == "file" || text == "regular") { kind = FileTreeKind::regular; return true; }
			if (text == "d" || text == "dir" || text == "directory") { kind = FileTreeKind::directory; return true; }
			if (text == "l" || text == "link" || text == "symlink") { kind = FileTreeKind::symlink; return true; }
			if (text == "fifo") { kind = FileTreeKind::fifo; return true; }
			if (text == "socket") { kind = FileTreeKind::socket; return true; }
			if (text == "block") { kind = FileTreeKind::block_device; return true; }
			if (text == "char") { kind = FileTreeKind::char_device; return true; }
			if (text == "other") { kind = FileTreeKind::other; return true; }
			return false;
		}

		bool parse_cli(int argc, char *argv[], int start, CliParsed &out, std::string &diag)
		{
			int i;
			bool end_options = false;

			for (i = start; i < argc; ++i)
			{
				std::string arg = (argv[i] != nullptr) ? std::string(argv[i]) : std::string();

				if (!end_options && arg == "--")
				{
					end_options = true;
					continue;
				}
				if (end_options)
				{
					out.pos.push_back(arg);
					continue;
				}
				if (arg == "silent") continue;
				if (arg == "-h")
				{
					out.help = true;
					out.used |= cli_opt_help;
					continue;
				}
				if (arg.size() >= 2 && arg[0] == '-' && arg[1] == '-')
				{
					if (arg == "--depth" || arg == "--limit" || arg == "--sort" ||
						arg == "--type" || arg == "--min-size" || arg == "--max-size")
					{
						std::string value;
						unsigned long long number = 0;

						if (i + 1 >= argc)
						{
							diag = "option requires a value: " + arg;
							return false;
						}
						value = (argv[i + 1] != nullptr) ? std::string(argv[i + 1]) : std::string();
						i++;
						if (arg == "--depth")
						{
							if (!parse_u64_decimal(value, number) || number > (unsigned long long)FILE_TREE_HARD_DEPTH_MAX)
							{
								diag = "invalid --depth value (expected 0..4096): " + value;
								return false;
							}
							out.build.max_depth = (size_t)number;
							out.used |= cli_opt_depth;
						}
						else if (arg == "--limit")
						{
							if (!parse_u64_decimal(value, number) || number == 0 ||
								number > (unsigned long long)FILE_TREE_MAX_ENTRIES)
							{
								diag = "invalid --limit value (expected 1..2000000): " + value;
								return false;
							}
							out.build.max_entries = (size_t)number;
							out.used |= cli_opt_limit;
						}
						else if (arg == "--sort")
						{
							if (value == "name") out.build.sort = FileTreeSort::name;
							else if (value == "size") out.build.sort = FileTreeSort::size;
							else if (value == "mtime") out.build.sort = FileTreeSort::mtime;
							else if (value == "none") out.build.sort = FileTreeSort::none;
							else
							{
								diag = "invalid --sort value (expected name|size|mtime|none): " + value;
								return false;
							}
							out.used |= cli_opt_sort;
						}
						else if (arg == "--type")
						{
							if (!parse_kind_name(value, out.kind))
							{
								diag = "invalid --type value (expected f|d|l|fifo|socket|block|char|other): " + value;
								return false;
							}
							out.filter_kind = true;
							out.used |= cli_opt_type;
						}
						else if (arg == "--min-size")
						{
							if (!parse_u64_decimal(value, number))
							{
								diag = "invalid --min-size value: " + value;
								return false;
							}
							out.has_min_size = true;
							out.min_size = number;
							out.used |= cli_opt_min_size;
						}
						else
						{
							if (!parse_u64_decimal(value, number))
							{
								diag = "invalid --max-size value: " + value;
								return false;
							}
							out.has_max_size = true;
							out.max_size = number;
							out.used |= cli_opt_max_size;
						}
						continue;
					}
					if (arg == "--follow") { out.build.follow_symlinks = true; out.used |= cli_opt_follow; continue; }
					if (arg == "--no-hidden") { out.build.include_hidden = false; out.used |= cli_opt_no_hidden; continue; }
					if (arg == "--attrs") { out.attrs = true; out.used |= cli_opt_attrs; continue; }
					if (arg == "--json") { out.json = true; out.used |= cli_opt_json; continue; }
					if (arg == "--help") { out.help = true; out.used |= cli_opt_help; continue; }
					if (arg == "--live") { out.live = true; out.used |= cli_opt_live; continue; }
					if (arg == "--recursive") { out.recursive = true; out.used |= cli_opt_recursive; continue; }
					if (arg == "--parents") { out.parents = true; out.used |= cli_opt_parents; continue; }
					if (arg == "--ignore-case") { out.ignore_case = true; out.used |= cli_opt_ignore_case; continue; }
					diag = "unknown option: " + arg;
					return false;
				}
				if (!arg.empty() && arg[0] == '-' && arg != "-")
				{
					diag = "unknown option: " + arg;
					return false;
				}
				out.pos.push_back(arg);
			}
			return true;
		}

		void cli_error(bool silent, const std::string &message)
		{
			if (!silent) std::fprintf(stderr, "Error: %s\n", message.c_str());
		}

		void print_tree_errors(const CfileTree &tree, bool silent)
		{
			size_t i;

			if (silent) return;
			for (i = 0; i < tree.errors().size(); ++i)
			{
				std::fprintf(stderr, "Error: %s\n", tree.errors()[i].text().c_str());
			}
		}

		void print_text(const std::string &text)
		{
			if (!text.empty()) std::fwrite(text.data(), 1, text.size(), stdout);
		}

		const unsigned CLI_ALLOW_TREE =
			cli_opt_depth | cli_opt_limit | cli_opt_follow | cli_opt_no_hidden |
			cli_opt_attrs | cli_opt_json | cli_opt_sort | cli_opt_help;
		const unsigned CLI_ALLOW_STAT =
			cli_opt_depth | cli_opt_limit | cli_opt_follow | cli_opt_no_hidden |
			cli_opt_json | cli_opt_sort | cli_opt_help;
		const unsigned CLI_ALLOW_FIND =
			cli_opt_depth | cli_opt_limit | cli_opt_follow | cli_opt_no_hidden |
			cli_opt_json | cli_opt_sort | cli_opt_help | cli_opt_type |
			cli_opt_min_size | cli_opt_max_size | cli_opt_ignore_case;
		const unsigned CLI_ALLOW_LCA =
			cli_opt_depth | cli_opt_limit | cli_opt_follow | cli_opt_no_hidden |
			cli_opt_json | cli_opt_sort | cli_opt_help;
		const unsigned CLI_ALLOW_HASH =
			cli_opt_depth | cli_opt_limit | cli_opt_follow | cli_opt_no_hidden |
			cli_opt_json | cli_opt_sort | cli_opt_help;
		const unsigned CLI_ALLOW_CHECK =
			cli_opt_depth | cli_opt_limit | cli_opt_follow | cli_opt_no_hidden |
			cli_opt_json | cli_opt_sort | cli_opt_help | cli_opt_live;
		const unsigned CLI_ALLOW_OP = cli_opt_json | cli_opt_help;

		const char *ftree_usage_text()
		{
			return
				"usage: file ftree <command> <dir> [args] [options]\n"
				"commands:\n"
				"  tree <dir> [options]                print a file tree\n"
				"  stat <dir> [options]                summary statistics\n"
				"  find <dir> [pattern] [options]      search names/attributes\n"
				"  lca <dir> <path1> <path2>           lowest common ancestor + distance\n"
				"  hash <dir> [options]                deterministic snapshot hash\n"
				"  check <dir> [--live] [options]      internal/live consistency check\n"
				"  mkdir <dir> <rel> [--parents]       create a directory\n"
				"  touch <dir> <rel>                   create/update a regular file\n"
				"  remove <dir> <rel> [--recursive]    remove a file/link/tree\n"
				"  rename <dir> <rel> <newpath>        rename/move inside the root\n"
				"  chmod <dir> <rel> <mode>            chmod (octal 0..07777)\n"
				"  times <dir> <rel> <unix_time>       set mtime (0..253402300799)\n"
				"options: --depth N --limit N --follow --no-hidden --attrs --json\n"
				"         --sort name|size|mtime|none --type f|d|l --min-size N --max-size N\n"
				"         --ignore-case --recursive --parents --live --help; use -- before names starting with -\n";
		}

		bool build_for_cli(CfileTree &tree, const std::string &root, const FileTreeOptions &opt,
			bool silent, const std::string &what)
		{
			if (tree.build(root, opt) == 0) return true;
			if (tree.errors().empty())
			{
				cli_error(silent, "cannot " + what + " tree: " + root);
			}
			else
			{
				print_tree_errors(tree, silent);
			}
			return false;
		}

		bool parse_mode_octal(const std::string &text, unsigned int &mode)
		{
			char *end = nullptr;
			unsigned long value;
			size_t i;

			if (text.empty()) return false;
			for (i = 0; i < text.size(); ++i)
			{
				if (text[i] < '0' || text[i] > '7') return false;
			}
			errno = 0;
			value = std::strtoul(text.c_str(), &end, 8);
			if (errno == ERANGE || end == text.c_str() || *end != '\0' || value > 07777UL) return false;
			mode = (unsigned int)value;
			return true;
		}

		std::string find_json(const CfileTree &tree, const FileTreeQuery &query,
			const std::vector<tree_node *> &matches)
		{
			std::string out;
			size_t i;

			out += "{\n";
			out += "  \"root\": " + json_quote(tree.root_path()) + ",\n";
			out += "  \"pattern\": " + json_quote(query.pattern) + ",\n";
			out += "  \"count\": " + uint_text((unsigned long long)matches.size()) + ",\n";
			out += "  \"matches\": [";
			for (i = 0; i < matches.size(); ++i)
			{
				if (i != 0) out += ",";
				out += "\n";
				append_node_summary_json(out, tree, matches[i], 2);
			}
			if (!matches.empty()) out += "\n  ";
			out += "]\n}\n";
			return out;
		}
	}

	int CfileTree::run_tree_cli(int argc, char *argv[], bool silent, int &ret)
	{
		CliParsed p;
		std::string diag;
		std::string root;
		CfileTree tree;
		size_t descendants;

		ret = -1;
		if (!parse_cli(argc, argv, 2, p, diag))
		{
			cli_error(silent, diag);
			return -1;
		}
		if (p.help)
		{
			std::printf("%s\n", FILE_TREE_HELP);
			ret = 0;
			return 0;
		}
		if (p.used & ~CLI_ALLOW_TREE)
		{
			cli_error(silent, "option is not supported by tree");
			return -1;
		}
		if (p.pos.size() > 1)
		{
			cli_error(silent, "tree accepts at most one directory argument");
			return -1;
		}
		root = p.pos.empty() ? std::string(".") : p.pos[0];
		if (!build_for_cli(tree, root, p.build, silent, "build")) return -1;
		if (p.json)
		{
			print_text(tree.to_json());
		}
		else
		{
			print_text(tree.render_tree(p.attrs));
			print_tree_errors(tree, silent);
		}
		descendants = (tree.stats().entries > 0) ? (tree.stats().entries - 1) : 0;
		ret = (descendants > (size_t)INT_MAX) ? INT_MAX : (int)descendants;
		return 0;
	}

	int CfileTree::run_ftree_cli(int argc, char *argv[], bool silent, int &ret)
	{
		CliParsed p;
		std::string diag;
		std::string sub;

		ret = -1;
		if (!parse_cli(argc, argv, 2, p, diag))
		{
			cli_error(silent, diag);
			return -1;
		}
		if (p.help)
		{
			print_text(std::string(ftree_usage_text()));
			ret = 0;
			return 0;
		}
		if (p.pos.empty())
		{
			cli_error(silent, "missing ftree command");
			print_text(std::string(ftree_usage_text()));
			return -1;
		}
		sub = p.pos[0];
		if (sub == "tree" || sub == "stat" || sub == "find" || sub == "lca" ||
			sub == "hash" || sub == "check" || sub == "mkdir" || sub == "touch" ||
			sub == "remove" || sub == "rename" || sub == "chmod" || sub == "times")
		{
			/* known command */
		}
		else
		{
			cli_error(silent, "unknown ftree command: " + sub);
			print_text(std::string(ftree_usage_text()));
			return -1;
		}
		if (sub == "tree")
		{
			unsigned allowed = CLI_ALLOW_TREE;

			if ((p.used & ~allowed) != 0)
			{
				cli_error(silent, "option is not supported by ftree tree");
				return -1;
			}
			if (p.pos.size() != 2)
			{
				cli_error(silent, "ftree tree requires exactly one directory");
				return -1;
			}
			{
				CfileTree tree;

				if (!build_for_cli(tree, p.pos[1], p.build, silent, "build")) return -1;
				if (p.json) print_text(tree.to_json());
				else
				{
					print_text(tree.render_tree(p.attrs));
					print_tree_errors(tree, silent);
				}
				ret = 0;
				return 0;
			}
		}
		if (sub == "stat")
		{
			if ((p.used & ~CLI_ALLOW_STAT) != 0)
			{
				cli_error(silent, "option is not supported by ftree stat");
				return -1;
			}
			if (p.pos.size() != 2)
			{
				cli_error(silent, "ftree stat requires exactly one directory");
				return -1;
			}
			{
				CfileTree tree;

				if (!build_for_cli(tree, p.pos[1], p.build, silent, "build")) return -1;
				print_text(tree.render_stats(p.json));
				if (!p.json) print_tree_errors(tree, silent);
				ret = 0;
				return 0;
			}
		}
		if (sub == "find")
		{
			FileTreeQuery query;
			std::vector<tree_node *> matches;
			std::string pattern;

			if ((p.used & ~CLI_ALLOW_FIND) != 0)
			{
				cli_error(silent, "option is not supported by ftree find");
				return -1;
			}
			if (p.pos.size() < 2 || p.pos.size() > 3)
			{
				cli_error(silent, "ftree find requires <dir> [pattern]");
				return -1;
			}
			pattern = (p.pos.size() == 3) ? p.pos[2] : std::string("*");
			{
				CfileTree tree;

				if (!build_for_cli(tree, p.pos[1], p.build, silent, "build")) return -1;
				query.pattern = pattern;
				query.filter_kind = p.filter_kind;
				query.kind = p.kind;
				query.has_min_size = p.has_min_size;
				query.min_size = p.min_size;
				query.has_max_size = p.has_max_size;
				query.max_size = p.max_size;
				query.include_root = false;
				query.case_insensitive = p.ignore_case;
				matches = tree.find(query);
				if (p.json)
				{
					print_text(find_json(tree, query, matches));
				}
				else
				{
					for (size_t i = 0; i < matches.size(); ++i)
					{
						std::string line = tree.path_of(matches[i]) + "\n";

						print_text(line);
					}
					print_tree_errors(tree, silent);
				}
				ret = 0;
				return 0;
			}
		}
		if (sub == "lca")
		{
			tree_node *a;
			tree_node *b;
			tree_node *l;

			if ((p.used & ~CLI_ALLOW_LCA) != 0)
			{
				cli_error(silent, "option is not supported by ftree lca");
				return -1;
			}
			if (p.pos.size() != 4)
			{
				cli_error(silent, "ftree lca requires <dir> <path1> <path2>");
				return -1;
			}
			{
				CfileTree tree;

				if (!build_for_cli(tree, p.pos[1], p.build, silent, "build")) return -1;
				a = tree.node_at(p.pos[2]);
				b = tree.node_at(p.pos[3]);
				if (a == nullptr)
				{
					cli_error(silent, "path not found: " + p.pos[2]);
					return -1;
				}
				if (b == nullptr)
				{
					cli_error(silent, "path not found: " + p.pos[3]);
					return -1;
				}
				l = tree.lca_nodes(a, b);
				if (l == nullptr)
				{
					cli_error(silent, "nodes are not connected");
					return -1;
				}
				if (p.json)
				{
					std::string out = "{\"root\": " + json_quote(tree.root_path()) +
						", \"lca\": " + json_quote(tree.relative_path_of(l)) +
						", \"lca_path\": " + json_quote(tree.path_of(l)) +
						", \"distance\": " + int_text((long long)tree.distance_nodes(a, b)) +
						", \"depth_a\": " + uint_text((unsigned long long)tree.depth_of(a)) +
						", \"depth_b\": " + uint_text((unsigned long long)tree.depth_of(b)) + "}\n";

					print_text(out);
				}
				else
				{
					std::string out;

					out += "lca=" + tree.relative_path_of(l) + "\n";
					out += "distance=" + int_text((long long)tree.distance_nodes(a, b)) + "\n";
					out += "depth_a=" + uint_text((unsigned long long)tree.depth_of(a)) + "\n";
					out += "depth_b=" + uint_text((unsigned long long)tree.depth_of(b)) + "\n";
					print_text(out);
				}
				print_tree_errors(tree, silent);
				ret = 0;
				return 0;
			}
		}
		if (sub == "hash")
		{
			unsigned long long h = 0;

			if ((p.used & ~CLI_ALLOW_HASH) != 0)
			{
				cli_error(silent, "option is not supported by ftree hash");
				return -1;
			}
			if (p.pos.size() != 2)
			{
				cli_error(silent, "ftree hash requires exactly one directory");
				return -1;
			}
			{
				CfileTree tree;

				if (!build_for_cli(tree, p.pos[1], p.build, silent, "build")) return -1;
				if (!tree.snapshot_hash(h))
				{
					cli_error(silent, "cannot hash an empty/malformed tree");
					return -1;
				}
				if (p.json)
				{
					std::string out = "{\"root\": " + json_quote(tree.root_path()) +
						", \"hash\": " + json_quote(json_hex_u64(h)) +
						", \"entries\": " + uint_text((unsigned long long)tree.stats().entries) + "}\n";

					print_text(out);
				}
				else
				{
					print_text("hash=" + json_hex_u64(h) + "\n");
				}
				print_tree_errors(tree, silent);
				ret = 0;
				return 0;
			}
		}
		if (sub == "check")
		{
			std::vector<std::string> issues;
			bool ok;

			if ((p.used & ~CLI_ALLOW_CHECK) != 0)
			{
				cli_error(silent, "option is not supported by ftree check");
				return -1;
			}
			if (p.pos.size() != 2)
			{
				cli_error(silent, "ftree check requires exactly one directory");
				return -1;
			}
			{
				CfileTree tree;

				if (!build_for_cli(tree, p.pos[1], p.build, silent, "build")) return -1;
				ok = tree.check(p.live, issues);
				if (p.json)
				{
					std::string out = "{\n  \"ok\": " + json_bool(ok) +
						",\n  \"root\": " + json_quote(tree.root_path()) +
						",\n  \"live\": " + json_bool(p.live) +
						",\n  \"entries\": " + uint_text((unsigned long long)tree.stats().entries) +
						",\n  \"errors\": " + uint_text((unsigned long long)tree.errors().size()) +
						",\n  \"issues\": [";
					for (size_t i = 0; i < issues.size(); ++i)
					{
						if (i != 0) out += ",";
						out += "\n    " + json_quote(issues[i]);
					}
					if (!issues.empty()) out += "\n  ";
					out += "]\n}\n";
					print_text(out);
				}
				else
				{
					if (ok)
					{
						print_text("tree_check=ok entries=" + uint_text((unsigned long long)tree.stats().entries) +
							" errors=" + uint_text((unsigned long long)tree.errors().size()) +
							" live=" + std::string(p.live ? "1" : "0") + "\n");
					}
					else
					{
						std::string out = "tree_check=fail issues=" + uint_text((unsigned long long)issues.size()) + "\n";

						for (size_t i = 0; i < issues.size(); ++i)
						{
							out += "issue=" + issues[i] + "\n";
						}
						print_text(out);
					}
				}
				ret = ok ? 0 : -1;
				return ok ? 0 : -1;
			}
		}
		{
			/* management operations */
			bool is_op = (sub == "mkdir" || sub == "touch" || sub == "remove" ||
				sub == "rename" || sub == "chmod" || sub == "times");
			unsigned expected = 0;
			std::string rel;
			std::string op_error;
			int rc = -1;

			if (!is_op)
			{
				cli_error(silent, "unsupported ftree command: " + sub);
				return -1;
			}
			{
				unsigned allowed = CLI_ALLOW_OP;

				if (sub == "mkdir") allowed |= cli_opt_parents;
				if (sub == "remove") allowed |= cli_opt_recursive;
				if ((p.used & ~allowed) != 0)
				{
					cli_error(silent, "option is not supported by ftree " + sub);
					return -1;
				}
			}
			if (sub == "mkdir" || sub == "touch" || sub == "remove") expected = 3;
			else expected = 4;
			if (p.pos.size() != expected)
			{
				cli_error(silent, "wrong number of arguments for ftree " + sub);
				return -1;
			}
			{
				CfileTree tree;
				FileTreeOptions opt;

				if (!build_for_cli(tree, p.pos[1], opt, silent, "build")) return -1;
				rel = p.pos[2];
				if (sub == "mkdir")
				{
					rc = tree.make_directory(rel, p.parents, &op_error);
				}
				else if (sub == "touch")
				{
					rc = tree.touch_file(rel, &op_error);
				}
				else if (sub == "remove")
				{
					rc = tree.remove_path(rel, p.recursive, &op_error);
				}
				else if (sub == "rename")
				{
					rc = tree.rename_path(rel, p.pos[3], &op_error);
				}
				else if (sub == "chmod")
				{
					unsigned int mode = 0;

					if (!parse_mode_octal(p.pos[3], mode))
					{
						cli_error(silent, "mode must be octal 0..07777: " + p.pos[3]);
						return -1;
					}
					rc = tree.chmod_path(rel, mode, &op_error);
				}
				else
				{
					unsigned long long t = 0;

					if (!parse_u64_decimal(p.pos[3], t) || t > 253402300799ULL)
					{
						cli_error(silent, "time out of range 0..253402300799: " + p.pos[3]);
						return -1;
					}
					rc = tree.set_times_path(rel, (long long)t, &op_error);
				}
				if (rc != 0)
				{
					cli_error(silent, op_error.empty() ? ("ftree " + sub + " failed") : op_error);
					return -1;
				}
				if (p.json)
				{
					std::string out = "{\"ok\": true, \"operation\": " + json_quote(sub) +
						", \"path\": " + json_quote(rel) +
						", \"entries\": " + uint_text((unsigned long long)tree.stats().entries) +
						", \"errors\": " + uint_text((unsigned long long)tree.errors().size()) + "}\n";

					print_text(out);
				}
				else
				{
					print_text("ftree_op=ok op=" + sub + " path=" + rel +
						" entries=" + uint_text((unsigned long long)tree.stats().entries) + "\n");
				}
				print_tree_errors(tree, silent);
				ret = 0;
				return 0;
			}
		}
	}

}

