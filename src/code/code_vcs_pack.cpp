#include "code_vcs_pack.h"
#include "code_vcs.h"

#include <algorithm>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <utility>

#include "file/fileHash.h"

#if WINDOWS_OS
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#else
#include <dirent.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

//Ccode_vcs_pack (P121): self-developed pack container of the vcs engine.
//The byte layout is documented in code_vcs_pack.h; every multi byte integer is written and
//read as explicit little endian, the payload is stored verbatim (no zlib, no delta) and the
//object identity stays the repository SHA-256 oid. loose objects remain the primary store:
//Ccode_vcs_odb::read_object/has_object try the loose file first and only then call the read
//side declared in this header (code_vcs_pack_read_object/code_vcs_pack_has_object).

namespace n_code_vcs {

	//one loose object that is going to be appended to the pack (payload already parsed)
	struct code_vcs_pack_new_object
	{
		std::string oid;
		unsigned int type;
		std::vector<unsigned char> payload;
	};

	//------------------------------------------------------------------------------
	//little endian byte helpers (the container never depends on the host byte order)
	//------------------------------------------------------------------------------

	static void code_vcs_pack_put_u32(unsigned char *p, unsigned int value)
	{
		p[0] = (unsigned char)(value & 0xffu);
		p[1] = (unsigned char)((value >> 8) & 0xffu);
		p[2] = (unsigned char)((value >> 16) & 0xffu);
		p[3] = (unsigned char)((value >> 24) & 0xffu);
	}

	static void code_vcs_pack_put_u64(unsigned char *p, unsigned long long value)
	{
		size_t i;

		for (i = 0; i < 8; ++i) p[i] = (unsigned char)((value >> (8 * i)) & 0xffu);
	}

	static unsigned int code_vcs_pack_get_u32(const unsigned char *p)
	{
		return (unsigned int)p[0] | ((unsigned int)p[1] << 8) |
			((unsigned int)p[2] << 16) | ((unsigned int)p[3] << 24);
	}

	static unsigned long long code_vcs_pack_get_u64(const unsigned char *p)
	{
		unsigned long long value = 0;
		size_t i;

		for (i = 0; i < 8; ++i) value |= ((unsigned long long)p[i]) << (8 * i);
		return value;
	}

	//------------------------------------------------------------------------------
	//file helpers (the odb file helpers are private to their translation unit, so the pack
	//worker carries its own small seek/stat/read layer; errors go through `err`, not stdio)
	//------------------------------------------------------------------------------

	static std::string code_vcs_pack_num_text(unsigned long long value)
	{
		char buf[32];
		int n = snprintf(buf, sizeof(buf), "%llu", value);

		if (n < 0 || (size_t)n >= sizeof(buf)) return std::string("?");
		return std::string(buf, (size_t)n);
	}

	static std::string code_vcs_pack_path_of(const std::string &repo_dir)
	{
		return code_vcs_join(repo_dir, "objects.pack");
	}

	static std::string code_vcs_pack_index_path_of(const std::string &repo_dir)
	{
		return code_vcs_join(repo_dir, "objects.pack.idx");
	}

	static int code_vcs_pack_stream_size(FILE *fp, unsigned long long &size)
	{
#if WINDOWS_OS
		long long pos;

		if (_fseeki64(fp, 0, SEEK_END) != 0) return -1;
		pos = _ftelli64(fp);
		if (pos < 0) return -1;
		size = (unsigned long long)pos;
		if (_fseeki64(fp, 0, SEEK_SET) != 0) return -1;
#else
		off_t pos;

		if (fseeko(fp, 0, SEEK_END) != 0) return -1;
		pos = ftello(fp);
		if (pos < 0) return -1;
		size = (unsigned long long)pos;
		if (fseeko(fp, 0, SEEK_SET) != 0) return -1;
#endif
		return 0;
	}

	static int code_vcs_pack_read_at(FILE *fp, unsigned long long offset, void *buf, size_t size)
	{
#if WINDOWS_OS
		if (_fseeki64(fp, (long long)offset, SEEK_SET) != 0) return -1;
#else
		if (fseeko(fp, (off_t)offset, SEEK_SET) != 0) return -1;
#endif
		if (size == 0) return 0;
		if (fread(buf, 1, size, fp) != size) return -1;
		return 0;
	}

	//close a temporary stream and remove the temporary file (failure cleanup return 1)
	static int code_vcs_pack_cleanup(FILE *fp, const std::string &tmp_path)
	{
		if (fp) fclose(fp);
		if (!tmp_path.empty()) remove(tmp_path.c_str());
		return 1;
	}

	static int code_vcs_pack_open_read(const std::string &path, FILE *&fp,
		unsigned long long &size, std::string &err)
	{
		fp = nullptr;
		size = 0;
		fp = fopen(path.c_str(), "rb");
		if (!fp)
		{
			err = "can not open: " + path;
			return 1;
		}
		if (code_vcs_pack_stream_size(fp, size) != 0)
		{
			fclose(fp);
			fp = nullptr;
			err = "can not stat: " + path;
			return 1;
		}
		return 0;
	}

	static int code_vcs_pack_remove_dir(const std::string &dir)
	{
#if WINDOWS_OS
		if (RemoveDirectoryA(dir.c_str()) != 0) return 0;
#else
		if (rmdir(dir.c_str()) == 0) return 0;
#endif
		return -1;
	}

	//------------------------------------------------------------------------------
	//container headers and index
	//------------------------------------------------------------------------------

	static int code_vcs_pack_read_container_header(FILE *fp, unsigned long long size,
		const char *magic, const char *kind, unsigned int &count, std::string &err)
	{
		unsigned char header[CODE_VCS_PACK_HEADER];
		unsigned int version;

		if (size < (unsigned long long)CODE_VCS_PACK_HEADER)
		{
			err = std::string(kind) + " too small";
			return 1;
		}
		if (code_vcs_pack_read_at(fp, 0, header, sizeof(header)) != 0)
		{
			err = std::string("can not read ") + kind + " header";
			return 1;
		}
		if (memcmp(header, magic, 4) != 0)
		{
			err = std::string("invalid ") + kind + " magic";
			return 1;
		}
		version = code_vcs_pack_get_u32(header + 4);
		if (version != CODE_VCS_PACK_VERSION)
		{
			err = std::string("unsupported ") + kind + " version: " +
				code_vcs_pack_num_text((unsigned long long)version);
			return 1;
		}
		count = code_vcs_pack_get_u32(header + 8);
		if (count > CODE_VCS_PACK_MAX_OBJECTS)
		{
			err = std::string(kind) + " object count too large: " +
				code_vcs_pack_num_text((unsigned long long)count);
			return 1;
		}
		return 0;
	}

	static int code_vcs_pack_read_pack_header(FILE *fp, unsigned long long size,
		unsigned int &count, std::string &err)
	{
		if (size < (unsigned long long)(CODE_VCS_PACK_HEADER + CODE_VCS_PACK_TRAILER))
		{
			err = "pack too small";
			return 1;
		}
		return code_vcs_pack_read_container_header(fp, size, CODE_VCS_PACK_MAGIC, "pack",
			count, err);
	}

	static int code_vcs_pack_read_index_header(FILE *fp, unsigned long long size,
		unsigned int &count, std::string &err)
	{
		unsigned long long expected;

		if (size < (unsigned long long)CODE_VCS_PACK_INDEX_HEADER)
		{
			err = "index too small";
			return 1;
		}
		if (code_vcs_pack_read_container_header(fp, size, CODE_VCS_PACK_INDEX_MAGIC, "index",
			count, err) != 0)
		{
			return 1;
		}
		expected = (unsigned long long)CODE_VCS_PACK_INDEX_HEADER +
			(unsigned long long)CODE_VCS_PACK_INDEX_ENTRY * (unsigned long long)count;
		if (size != expected)
		{
			err = "index size mismatch: expected " + code_vcs_pack_num_text(expected) +
				" bytes, found " + code_vcs_pack_num_text(size);
			return 1;
		}
		return 0;
	}

	//load and structurally validate objects.pack.idx: header, exact file size, oid strictly
	//ascending (one entry per object), record offsets inside the record area
	static int code_vcs_pack_load_index(const std::string &idx_path, unsigned long long pack_size,
		std::vector<code_vcs_pack_entry> &entries, std::string &err)
	{
		FILE *fp;
		unsigned long long size = 0;
		unsigned int count = 0;
		unsigned char raw[CODE_VCS_PACK_INDEX_ENTRY];
		unsigned int i;

		entries.clear();
		if (code_vcs_pack_open_read(idx_path, fp, size, err) != 0) return 1;
		if (code_vcs_pack_read_index_header(fp, size, count, err) != 0)
		{
			fclose(fp);
			return 1;
		}
		entries.resize((size_t)count);
		for (i = 0; i < count; ++i)
		{
			unsigned long long offset = (unsigned long long)CODE_VCS_PACK_INDEX_HEADER +
				(unsigned long long)CODE_VCS_PACK_INDEX_ENTRY * (unsigned long long)i;

			if (code_vcs_pack_read_at(fp, offset, raw, sizeof(raw)) != 0)
			{
				fclose(fp);
				entries.clear();
				err = "can not read index entry";
				return 1;
			}
			entries[i].oid = code_vcs_bytes_to_hex(raw, 32);
			entries[i].offset = code_vcs_pack_get_u64(raw + 32);
		}
		fclose(fp);
		for (i = 1; i < count; ++i)
		{
			if (!(entries[i - 1].oid < entries[i].oid))
			{
				err = "index not sorted at: " + entries[i].oid;
				entries.clear();
				return 1;
			}
		}
		for (i = 0; i < count; ++i)
		{
			if (entries[i].offset < (unsigned long long)CODE_VCS_PACK_HEADER ||
				entries[i].offset + (unsigned long long)CODE_VCS_PACK_RECORD_HEADER >
				pack_size - (unsigned long long)CODE_VCS_PACK_TRAILER)
			{
				err = "record offset out of range: " + entries[i].oid;
				entries.clear();
				return 1;
			}
		}
		return 0;
	}

	static bool code_vcs_pack_entry_find(const std::vector<code_vcs_pack_entry> &entries,
		const std::string &oid)
	{
		size_t lower = 0;
		size_t upper = entries.size();

		while (lower < upper)
		{
			size_t mid = (lower + upper) / 2;

			if (entries[mid].oid == oid) return true;
			if (entries[mid].oid < oid) lower = mid + 1;
			else upper = mid;
		}
		return false;
	}

	static bool code_vcs_pack_entry_less(const code_vcs_pack_entry &a,
		const code_vcs_pack_entry &b)
	{
		return a.oid < b.oid;
	}

	static bool code_vcs_pack_offset_less(const code_vcs_pack_entry &a,
		const code_vcs_pack_entry &b)
	{
		return a.offset < b.offset;
	}

	//light index lookup of the read path (loose object fallback and has_object): binary
	//search the on-disk index without loading every entry; a missing or unreadable index is
	//reported as "not found" so the caller keeps its old loose-only behavior
	static int code_vcs_pack_lookup(const std::string &repo_dir, const std::string &oid,
		unsigned long long &offset, bool &found)
	{
		std::string pack_path = code_vcs_pack_path_of(repo_dir);
		std::string idx_path = code_vcs_pack_index_path_of(repo_dir);
		std::vector<unsigned char> want;
		FILE *ip = nullptr;
		FILE *pp = nullptr;
		unsigned long long idx_size = 0;
		unsigned long long pack_size = 0;
		unsigned int count = 0;
		std::string err;
		size_t lower;
		size_t upper;

		found = false;
		offset = 0;
		if (repo_dir.empty() || !code_vcs_file_exists(idx_path) ||
			!code_vcs_file_exists(pack_path))
		{
			return 1;
		}
		if (!code_vcs_hex_to_bytes(oid, want) || want.size() != 32) return 1;
		if (code_vcs_pack_open_read(idx_path, ip, idx_size, err) != 0) return 1;
		if (code_vcs_pack_read_index_header(ip, idx_size, count, err) != 0)
		{
			fclose(ip);
			return 1;
		}
		if (code_vcs_pack_open_read(pack_path, pp, pack_size, err) != 0)
		{
			fclose(ip);
			return 1;
		}
		fclose(pp);
		lower = 0;
		upper = count;
		while (lower < upper)
		{
			unsigned char raw[CODE_VCS_PACK_INDEX_ENTRY];
			size_t mid = (lower + upper) / 2;
			unsigned long long entry_offset = (unsigned long long)CODE_VCS_PACK_INDEX_HEADER +
				(unsigned long long)CODE_VCS_PACK_INDEX_ENTRY * (unsigned long long)mid;
			int cmp;

			if (code_vcs_pack_read_at(ip, entry_offset, raw, sizeof(raw)) != 0)
			{
				fclose(ip);
				return 1;
			}
			cmp = memcmp(raw, &want[0], 32);
			if (cmp == 0)
			{
				offset = code_vcs_pack_get_u64(raw + 32);
				found = true;
				break;
			}
			if (cmp < 0) lower = mid + 1;
			else upper = mid;
		}
		fclose(ip);
		if (found &&
			(offset < (unsigned long long)CODE_VCS_PACK_HEADER ||
			 offset + (unsigned long long)CODE_VCS_PACK_RECORD_HEADER >
			 pack_size - (unsigned long long)CODE_VCS_PACK_TRAILER))
		{
			found = false;
			offset = 0;
		}
		return 0;
	}

	//------------------------------------------------------------------------------
	//record, envelope and hash helpers
	//------------------------------------------------------------------------------

	//read one record at `offset`: type byte, raw 32 byte oid and payload; the caller checks
	//the oid against the index and the trailer range against the file size
	static int code_vcs_pack_read_record(FILE *fp, unsigned long long pack_size,
		unsigned long long offset, std::vector<unsigned char> &raw_oid, unsigned int &type,
		std::vector<unsigned char> &payload, std::string &err)
	{
		unsigned char head[CODE_VCS_PACK_RECORD_HEADER];
		unsigned long long payload_size;
		std::string name;

		raw_oid.clear();
		payload.clear();
		type = 0;
		if (offset < (unsigned long long)CODE_VCS_PACK_HEADER ||
			offset + (unsigned long long)CODE_VCS_PACK_RECORD_HEADER >
			pack_size - (unsigned long long)CODE_VCS_PACK_TRAILER)
		{
			err = "record offset out of range";
			return 1;
		}
		if (code_vcs_pack_read_at(fp, offset, head, sizeof(head)) != 0)
		{
			err = "can not read record header";
			return 1;
		}
		type = (unsigned int)head[0];
		if (!code_vcs_pack_type_name(type, name))
		{
			err = "object type invalid";
			return 1;
		}
		raw_oid.assign(head + 1, head + 33);
		payload_size = code_vcs_pack_get_u64(head + 33);
		if (payload_size > (unsigned long long)CODE_VCS_MAX_FILE)
		{
			err = "object payload too large";
			return 1;
		}
		if (offset + (unsigned long long)CODE_VCS_PACK_RECORD_HEADER + payload_size >
			pack_size - (unsigned long long)CODE_VCS_PACK_TRAILER)
		{
			err = "object payload out of range";
			return 1;
		}
		if (payload_size > 0)
		{
			payload.assign((size_t)payload_size, 0);
			if (code_vcs_pack_read_at(fp, offset + CODE_VCS_PACK_RECORD_HEADER,
				&payload[0], (size_t)payload_size) != 0)
			{
				err = "can not read object payload";
				return 1;
			}
		}
		return 0;
	}

	//build the raw native object bytes "<type> <decimal size>\0<payload>"
	static int code_vcs_pack_build_envelope(unsigned int type,
		const std::vector<unsigned char> &payload, std::vector<unsigned char> &blob)
	{
		char header[CODE_VCS_MAX_HEADER];
		std::string name;
		int n;

		blob.clear();
		if (!code_vcs_pack_type_name(type, name)) return 1;
		n = snprintf(header, sizeof(header), "%s %llu", name.c_str(),
			(unsigned long long)payload.size());
		if (n < 0 || (size_t)n >= sizeof(header)) return 1;
		blob.reserve((size_t)n + 1 + payload.size());
		blob.insert(blob.end(), header, header + n);
		blob.push_back((unsigned char)0);
		blob.insert(blob.end(), payload.begin(), payload.end());
		return 0;
	}

	static int code_vcs_pack_temp_dir(std::string &dir)
	{
		const char *tmp = getenv("TEMP");

		if (!tmp) tmp = getenv("TMP");
		if (!tmp) tmp = getenv("TMPDIR");
		if (!tmp) tmp = ".";
		if (strlen(tmp) >= CODE_VCS_MAX_PATH - 64) return 1;
		dir = tmp;
		return 0;
	}

	//SHA-256 hex of an in-memory buffer (the repository hash helper works on file names, so
	//the bytes are spooled through one temporary file exactly like Ccode_vcs_odb::hash_blob)
	static int code_vcs_pack_sha256_bytes(const std::vector<unsigned char> &data,
		std::string &hex, std::string &err)
	{
		std::string dir;
		std::string tmp_path;
		char path[CODE_VCS_MAX_PATH];
		char out[65];
		FILE *fp = nullptr;

		hex.clear();
		if (code_vcs_pack_temp_dir(dir) != 0)
		{
			err = "temporary directory path is too long";
			return 1;
		}
		if (code_vcs_open_temp(dir, "code_vcs_pack_", tmp_path, &fp) != 0)
		{
			err = "can not create temporary hash file";
			return 1;
		}
		if (code_vcs_write_stream(fp, data.empty() ? nullptr : &data[0], data.size()) != 0 ||
			fflush(fp) != 0)
		{
			err = "can not write temporary hash file: " + tmp_path;
			return code_vcs_pack_cleanup(fp, tmp_path);
		}
		if (fclose(fp) != 0)
		{
			err = "can not close temporary hash file: " + tmp_path;
			fp = nullptr;
			return code_vcs_pack_cleanup(fp, tmp_path);
		}
		fp = nullptr;
		if (tmp_path.size() >= sizeof(path))
		{
			err = "temporary hash path is too long";
			return code_vcs_pack_cleanup(fp, tmp_path);
		}
		memcpy(path, tmp_path.c_str(), tmp_path.size() + 1);
		if (CfileHash::sha256_hex(path, out, sizeof(out)) != 0)
		{
			err = "sha256 failed for temporary hash file: " + tmp_path;
			return code_vcs_pack_cleanup(fp, tmp_path);
		}
		if (remove(tmp_path.c_str()) != 0)
		{
			err = "can not remove temporary hash file: " + tmp_path;
			return 1;
		}
		hex.assign(out, 64);
		return 0;
	}

	//SHA-256 hex of the first `length` bytes of one file (pack trailer verification)
	static int code_vcs_pack_sha256_prefix(const std::string &path, unsigned long long length,
		std::string &hex, std::string &err)
	{
		std::string dir;
		std::string tmp_path;
		char tmp_name[CODE_VCS_MAX_PATH];
		char out[65];
		unsigned char buf[65536];
		unsigned long long left = length;
		FILE *in = nullptr;
		FILE *out_fp = nullptr;

		hex.clear();
		in = fopen(path.c_str(), "rb");
		if (!in)
		{
			err = "can not open: " + path;
			return 1;
		}
		if (code_vcs_pack_temp_dir(dir) != 0)
		{
			fclose(in);
			err = "temporary directory path is too long";
			return 1;
		}
		if (code_vcs_open_temp(dir, "code_vcs_pack_", tmp_path, &out_fp) != 0)
		{
			fclose(in);
			err = "can not create temporary hash file";
			return 1;
		}
		while (left > 0)
		{
			size_t want = left < sizeof(buf) ? (size_t)left : sizeof(buf);

			if (fread(buf, 1, want, in) != want)
			{
				fclose(in);
				err = "can not read: " + path;
				return code_vcs_pack_cleanup(out_fp, tmp_path);
			}
			if (code_vcs_write_stream(out_fp, buf, want) != 0)
			{
				fclose(in);
				err = "can not write temporary hash file: " + tmp_path;
				return code_vcs_pack_cleanup(out_fp, tmp_path);
			}
			left -= want;
		}
		if (fclose(in) != 0)
		{
			err = "can not close: " + path;
			return code_vcs_pack_cleanup(out_fp, tmp_path);
		}
		if (fflush(out_fp) != 0)
		{
			err = "can not flush temporary hash file: " + tmp_path;
			return code_vcs_pack_cleanup(out_fp, tmp_path);
		}
		if (fclose(out_fp) != 0)
		{
			err = "can not close temporary hash file: " + tmp_path;
			out_fp = nullptr;
			return code_vcs_pack_cleanup(out_fp, tmp_path);
		}
		out_fp = nullptr;
		if (tmp_path.size() >= sizeof(tmp_name))
		{
			err = "temporary hash path is too long";
			return code_vcs_pack_cleanup(out_fp, tmp_path);
		}
		memcpy(tmp_name, tmp_path.c_str(), tmp_path.size() + 1);
		if (CfileHash::sha256_hex(tmp_name, out, sizeof(out)) != 0)
		{
			err = "sha256 failed for temporary hash file: " + tmp_path;
			return code_vcs_pack_cleanup(out_fp, tmp_path);
		}
		if (remove(tmp_path.c_str()) != 0)
		{
			err = "can not remove temporary hash file: " + tmp_path;
			return 1;
		}
		hex.assign(out, 64);
		return 0;
	}

	static int code_vcs_pack_sha256_file(const std::string &path, std::string &hex,
		std::string &err)
	{
		char name[CODE_VCS_MAX_PATH];
		char out[65];

		hex.clear();
		if (path.empty() || path.size() >= sizeof(name))
		{
			err = "path too long for sha256: " + path;
			return 1;
		}
		memcpy(name, path.c_str(), path.size() + 1);
		if (CfileHash::sha256_hex(name, out, sizeof(out)) != 0)
		{
			err = "sha256 failed for: " + path;
			return 1;
		}
		hex.assign(out, 64);
		return 0;
	}

	//------------------------------------------------------------------------------
	//loose object enumeration (shards <2 hex>/<62 hex>, non object files are skipped)
	//------------------------------------------------------------------------------

	static int code_vcs_pack_hex2(const std::string &s)
	{
		size_t i;

		if (s.size() != 2) return 0;
		for (i = 0; i < 2; ++i)
		{
			char c = s[i];

			if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
				(c >= 'A' && c <= 'F')))
			{
				return 0;
			}
		}
		return 1;
	}

	static int code_vcs_pack_list_loose(const std::string &repo_dir,
		std::vector<std::string> &oids, std::vector<std::string> &paths,
		std::vector<std::string> &fan_dirs, std::string &err)
	{
		std::string objects_dir = code_vcs_join(repo_dir, "objects");
		std::vector<std::string> fans;
		std::vector<int> fan_is_dir;
		std::vector<std::pair<std::string, std::string> > items;
		size_t i;

		oids.clear();
		paths.clear();
		fan_dirs.clear();
		if (!code_vcs_dir_exists(objects_dir))
		{
			err = "object store not found: " + objects_dir;
			return 1;
		}
		if (code_vcs_list_dir(objects_dir, fans, fan_is_dir) != 0)
		{
			err = "can not open object store: " + objects_dir;
			return 1;
		}
		for (i = 0; i < fans.size(); ++i)
		{
			std::string fan_dir;
			std::vector<std::string> names;
			std::vector<int> name_is_dir;
			size_t k;

			if (!fan_is_dir[i]) continue;
			if (!code_vcs_pack_hex2(fans[i])) continue;
			fan_dir = code_vcs_join(objects_dir, fans[i]);
			if (code_vcs_list_dir(fan_dir, names, name_is_dir) != 0)
			{
				err = "can not open object directory: " + fan_dir;
				return 1;
			}
			for (k = 0; k < names.size(); ++k)
			{
				std::string oid;

				if (name_is_dir[k]) continue;
				if (names[k].size() != 62) continue;
				oid = code_vcs_lower(fans[i] + names[k]);
				if (!code_vcs_is_sha(oid)) continue;
				items.push_back(std::make_pair(oid, code_vcs_join(fan_dir, names[k])));
			}
			fan_dirs.push_back(fan_dir);
		}
		std::sort(items.begin(), items.end());
		oids.resize(items.size());
		paths.resize(items.size());
		for (i = 0; i < items.size(); ++i)
		{
			oids[i] = items[i].first;
			paths[i] = items[i].second;
		}
		std::sort(fan_dirs.begin(), fan_dirs.end());
		fan_dirs.erase(std::unique(fan_dirs.begin(), fan_dirs.end()), fan_dirs.end());
		return 0;
	}

	//------------------------------------------------------------------------------
	//pack writer (same directory temporary file + rename; the index is written next to it)
	//------------------------------------------------------------------------------

	static int code_vcs_pack_write_pack_temp(const std::string &repo_dir, bool has_old,
		const std::string &old_pack_path, unsigned long long old_records, unsigned int old_count,
		std::vector<code_vcs_pack_new_object> &new_objects,
		std::vector<code_vcs_pack_entry> &new_entries, std::string &tmp_pack,
		unsigned long long &pack_bytes, std::string &err)
	{
		unsigned char header[CODE_VCS_PACK_HEADER];
		unsigned char record[CODE_VCS_PACK_RECORD_HEADER];
		unsigned char trailer[CODE_VCS_PACK_TRAILER];
		std::vector<unsigned char> raw_oid;
		std::vector<unsigned char> trailer_bytes;
		std::string hex;
		unsigned long long offset;
		unsigned long long total_objects;
		FILE *fp = nullptr;
		size_t i;

		tmp_pack.clear();
		pack_bytes = 0;
		new_entries.clear();
		total_objects = (unsigned long long)old_count + (unsigned long long)new_objects.size();
		if (total_objects > (unsigned long long)CODE_VCS_PACK_MAX_OBJECTS)
		{
			err = "too many objects in one pack: " + code_vcs_pack_num_text(total_objects);
			return 1;
		}
		if (code_vcs_open_temp(repo_dir, "objects.pack_", tmp_pack, &fp) != 0)
		{
			err = "can not create temporary pack under: " + repo_dir;
			return 1;
		}
		memcpy(header, CODE_VCS_PACK_MAGIC, 4);
		code_vcs_pack_put_u32(header + 4, CODE_VCS_PACK_VERSION);
		code_vcs_pack_put_u32(header + 8, (unsigned int)total_objects);
		if (code_vcs_write_stream(fp, header, sizeof(header)) != 0)
		{
			err = "can not write pack header";
			return code_vcs_pack_cleanup(fp, tmp_pack);
		}
		if (has_old)
		{
			FILE *old_fp = fopen(old_pack_path.c_str(), "rb");
			unsigned char buf[65536];
			unsigned long long left = old_records;

			if (!old_fp)
			{
				err = "can not open existing pack: " + old_pack_path;
				return code_vcs_pack_cleanup(fp, tmp_pack);
			}
			if (code_vcs_pack_read_at(old_fp, CODE_VCS_PACK_HEADER, nullptr, 0) != 0)
			{
				fclose(old_fp);
				err = "can not seek existing pack: " + old_pack_path;
				return code_vcs_pack_cleanup(fp, tmp_pack);
			}
			while (left > 0)
			{
				size_t want = left < sizeof(buf) ? (size_t)left : sizeof(buf);

				if (fread(buf, 1, want, old_fp) != want)
				{
					fclose(old_fp);
					err = "can not read existing pack: " + old_pack_path;
					return code_vcs_pack_cleanup(fp, tmp_pack);
				}
				if (code_vcs_write_stream(fp, buf, want) != 0)
				{
					fclose(old_fp);
					err = "can not write pack records";
					return code_vcs_pack_cleanup(fp, tmp_pack);
				}
				left -= want;
			}
			fclose(old_fp);
		}
		offset = (unsigned long long)CODE_VCS_PACK_HEADER + old_records;
		for (i = 0; i < new_objects.size(); ++i)
		{
			code_vcs_pack_entry entry;

			if (!code_vcs_hex_to_bytes(new_objects[i].oid, raw_oid) || raw_oid.size() != 32)
			{
				err = "invalid object name: " + new_objects[i].oid;
				return code_vcs_pack_cleanup(fp, tmp_pack);
			}
			record[0] = (unsigned char)new_objects[i].type;
			memcpy(record + 1, &raw_oid[0], 32);
			code_vcs_pack_put_u64(record + 33,
				(unsigned long long)new_objects[i].payload.size());
			if (code_vcs_write_stream(fp, record, sizeof(record)) != 0 ||
				code_vcs_write_stream(fp, new_objects[i].payload.empty() ? nullptr :
					&new_objects[i].payload[0], new_objects[i].payload.size()) != 0)
			{
				err = "can not write pack record: " + new_objects[i].oid;
				return code_vcs_pack_cleanup(fp, tmp_pack);
			}
			entry.oid = new_objects[i].oid;
			entry.offset = offset;
			new_entries.push_back(entry);
			offset += (unsigned long long)CODE_VCS_PACK_RECORD_HEADER +
				(unsigned long long)new_objects[i].payload.size();
		}
		if (code_vcs_sync_stream(fp) != 0)
		{
			err = "can not flush pack";
			return code_vcs_pack_cleanup(fp, tmp_pack);
		}
		if (fclose(fp) != 0)
		{
			err = "can not close pack";
			fp = nullptr;
			return code_vcs_pack_cleanup(fp, tmp_pack);
		}
		fp = nullptr;
		if (code_vcs_pack_sha256_file(tmp_pack, hex, err) != 0) return code_vcs_pack_cleanup(fp, tmp_pack);
		if (!code_vcs_hex_to_bytes(hex, trailer_bytes) || trailer_bytes.size() != 32)
		{
			err = "can not build pack trailer";
			return code_vcs_pack_cleanup(fp, tmp_pack);
		}
		memcpy(trailer, &trailer_bytes[0], 32);
		fp = fopen(tmp_pack.c_str(), "ab");
		if (!fp)
		{
			err = "can not reopen temporary pack: " + tmp_pack;
			return code_vcs_pack_cleanup(fp, tmp_pack);
		}
		if (code_vcs_write_stream(fp, trailer, sizeof(trailer)) != 0 || fflush(fp) != 0)
		{
			err = "can not write pack trailer";
			return code_vcs_pack_cleanup(fp, tmp_pack);
		}
		if (fclose(fp) != 0)
		{
			err = "can not close pack";
			fp = nullptr;
			return code_vcs_pack_cleanup(fp, tmp_pack);
		}
		fp = nullptr;
		pack_bytes = offset + (unsigned long long)CODE_VCS_PACK_TRAILER;
		return 0;
	}

	static int code_vcs_pack_write_index_temp(const std::string &repo_dir,
		std::vector<code_vcs_pack_entry> &entries, std::string &tmp_idx, std::string &err)
	{
		std::vector<code_vcs_pack_entry> sorted = entries;
		unsigned char header[CODE_VCS_PACK_INDEX_HEADER];
		unsigned char raw[CODE_VCS_PACK_INDEX_ENTRY];
		std::vector<unsigned char> raw_oid;
		FILE *fp = nullptr;
		size_t i;

		tmp_idx.clear();
		if (sorted.size() > (size_t)CODE_VCS_PACK_MAX_OBJECTS)
		{
			err = "too many objects in one index: " + code_vcs_pack_num_text(
				(unsigned long long)sorted.size());
			return 1;
		}
		std::sort(sorted.begin(), sorted.end(), code_vcs_pack_entry_less);
		for (i = 1; i < sorted.size(); ++i)
		{
			if (!(sorted[i - 1].oid < sorted[i].oid))
			{
				err = "duplicate object name: " + sorted[i].oid;
				return 1;
			}
		}
		if (code_vcs_open_temp(repo_dir, "objects.pack.idx_", tmp_idx, &fp) != 0)
		{
			err = "can not create temporary pack index under: " + repo_dir;
			return 1;
		}
		memcpy(header, CODE_VCS_PACK_INDEX_MAGIC, 4);
		code_vcs_pack_put_u32(header + 4, CODE_VCS_PACK_VERSION);
		code_vcs_pack_put_u32(header + 8, (unsigned int)sorted.size());
		if (code_vcs_write_stream(fp, header, sizeof(header)) != 0)
		{
			err = "can not write pack index header";
			return code_vcs_pack_cleanup(fp, tmp_idx);
		}
		for (i = 0; i < sorted.size(); ++i)
		{
			if (!code_vcs_hex_to_bytes(sorted[i].oid, raw_oid) || raw_oid.size() != 32)
			{
				err = "invalid object name: " + sorted[i].oid;
				return code_vcs_pack_cleanup(fp, tmp_idx);
			}
			memcpy(raw, &raw_oid[0], 32);
			code_vcs_pack_put_u64(raw + 32, sorted[i].offset);
			if (code_vcs_write_stream(fp, raw, sizeof(raw)) != 0)
			{
				err = "can not write pack index entry: " + sorted[i].oid;
				return code_vcs_pack_cleanup(fp, tmp_idx);
			}
		}
		if (code_vcs_sync_stream(fp) != 0)
		{
			err = "can not flush pack index";
			return code_vcs_pack_cleanup(fp, tmp_idx);
		}
		if (fclose(fp) != 0)
		{
			err = "can not close pack index";
			fp = nullptr;
			return code_vcs_pack_cleanup(fp, tmp_idx);
		}
		return 0;
	}

	//------------------------------------------------------------------------------
	//full pack verification (header, index, records, envelope hashes, trailer checksum)
	//------------------------------------------------------------------------------

	static int code_vcs_pack_verify_file(const std::string &repo_dir,
		std::vector<code_vcs_pack_entry> *entries_out, unsigned long long &objects,
		std::string &err)
	{
		std::string pack_path = code_vcs_pack_path_of(repo_dir);
		std::string idx_path = code_vcs_pack_index_path_of(repo_dir);
		std::vector<code_vcs_pack_entry> entries;
		std::vector<code_vcs_pack_entry> by_offset;
		unsigned long long pack_size = 0;
		unsigned long long expected;
		unsigned int pack_count = 0;
		FILE *fp = nullptr;
		size_t i;

		objects = 0;
		if (!code_vcs_file_exists(pack_path))
		{
			err = "pack not found: " + pack_path;
			return 1;
		}
		if (!code_vcs_file_exists(idx_path))
		{
			err = "index missing";
			return 1;
		}
		if (code_vcs_pack_open_read(pack_path, fp, pack_size, err) != 0) return 1;
		if (code_vcs_pack_read_pack_header(fp, pack_size, pack_count, err) != 0)
		{
			fclose(fp);
			return 1;
		}
		if (code_vcs_pack_load_index(idx_path, pack_size, entries, err) != 0)
		{
			fclose(fp);
			return 1;
		}
		if ((unsigned long long)entries.size() != (unsigned long long)pack_count)
		{
			fclose(fp);
			err = "index object count mismatch: index=" +
				code_vcs_pack_num_text((unsigned long long)entries.size()) + " pack=" +
				code_vcs_pack_num_text((unsigned long long)pack_count);
			return 1;
		}
		by_offset = entries;
		std::sort(by_offset.begin(), by_offset.end(), code_vcs_pack_offset_less);
		expected = (unsigned long long)CODE_VCS_PACK_HEADER;
		for (i = 0; i < by_offset.size(); ++i)
		{
			std::vector<unsigned char> raw_oid;
			std::vector<unsigned char> payload;
			std::vector<unsigned char> envelope;
			unsigned int type = 0;
			std::string hex;
			std::string hash_err;

			if (by_offset[i].offset != expected)
			{
				fclose(fp);
				err = "record offset mismatch at: " + by_offset[i].oid;
				return 1;
			}
			if (code_vcs_pack_read_record(fp, pack_size, by_offset[i].offset, raw_oid, type,
				payload, err) != 0)
			{
				fclose(fp);
				err = "record at " + by_offset[i].oid + ": " + err;
				return 1;
			}
			if (code_vcs_bytes_to_hex(raw_oid.empty() ? nullptr : &raw_oid[0],
				raw_oid.size()) != by_offset[i].oid)
			{
				fclose(fp);
				err = "object oid mismatch: " + by_offset[i].oid;
				return 1;
			}
			if (code_vcs_pack_build_envelope(type, payload, envelope) != 0 ||
				code_vcs_pack_sha256_bytes(envelope, hex, hash_err) != 0)
			{
				fclose(fp);
				err = "can not hash object: " + by_offset[i].oid +
					(hash_err.empty() ? std::string() : ": " + hash_err);
				return 1;
			}
			if (hex != by_offset[i].oid)
			{
				fclose(fp);
				err = "object checksum mismatch: " + by_offset[i].oid;
				return 1;
			}
			expected = by_offset[i].offset + (unsigned long long)CODE_VCS_PACK_RECORD_HEADER +
				(unsigned long long)payload.size();
		}
		if (expected != pack_size - (unsigned long long)CODE_VCS_PACK_TRAILER)
		{
			fclose(fp);
			err = "record area size mismatch";
			return 1;
		}
		{
			unsigned char trailer[CODE_VCS_PACK_TRAILER];
			std::string hex;
			std::string want;

			if (code_vcs_pack_read_at(fp, pack_size - (unsigned long long)CODE_VCS_PACK_TRAILER,
				trailer, sizeof(trailer)) != 0)
			{
				fclose(fp);
				err = "can not read pack trailer";
				return 1;
			}
			want = code_vcs_bytes_to_hex(trailer, sizeof(trailer));
			if (code_vcs_pack_sha256_prefix(pack_path,
				pack_size - (unsigned long long)CODE_VCS_PACK_TRAILER, hex, err) != 0)
			{
				fclose(fp);
				return 1;
			}
			if (hex != want)
			{
				fclose(fp);
				err = "trailer checksum mismatch";
				return 1;
			}
		}
		fclose(fp);
		if (entries_out) *entries_out = entries;
		objects = (unsigned long long)pack_count;
		return 0;
	}

	//------------------------------------------------------------------------------
	//declared helpers
	//------------------------------------------------------------------------------

	bool code_vcs_pack_type_name(unsigned int type, std::string &name)
	{
		name.clear();
		if (type == CODE_VCS_PACK_TYPE_BLOB) name = "blob";
		else if (type == CODE_VCS_PACK_TYPE_TREE) name = "tree";
		else if (type == CODE_VCS_PACK_TYPE_COMMIT) name = "commit";
		else if (type == CODE_VCS_PACK_TYPE_TAG) name = "tag";
		return !name.empty();
	}

	int code_vcs_pack_type_value(const std::string &name, unsigned int &type)
	{
		type = 0;
		if (name == "blob") type = CODE_VCS_PACK_TYPE_BLOB;
		else if (name == "tree") type = CODE_VCS_PACK_TYPE_TREE;
		else if (name == "commit") type = CODE_VCS_PACK_TYPE_COMMIT;
		else if (name == "tag") type = CODE_VCS_PACK_TYPE_TAG;
		return type == 0 ? 1 : 0;
	}

	int code_vcs_pack_read_object(const std::string &repo_dir, const std::string &oid,
		std::vector<unsigned char> &blob)
	{
		std::string pack_path = code_vcs_pack_path_of(repo_dir);
		unsigned long long offset = 0;
		unsigned long long pack_size = 0;
		bool found = false;
		std::vector<unsigned char> raw_oid;
		std::vector<unsigned char> payload;
		unsigned int type = 0;
		std::string err;
		FILE *fp = nullptr;

		blob.clear();
		if (repo_dir.empty() || !code_vcs_is_sha(oid)) return 1;
		if (code_vcs_pack_lookup(repo_dir, oid, offset, found) != 0 || !found) return 1;
		if (code_vcs_pack_open_read(pack_path, fp, pack_size, err) != 0) return 1;
		if (code_vcs_pack_read_record(fp, pack_size, offset, raw_oid, type, payload, err) != 0)
		{
			fclose(fp);
			return 1;
		}
		fclose(fp);
		if (code_vcs_bytes_to_hex(raw_oid.empty() ? nullptr : &raw_oid[0], raw_oid.size()) != oid)
		{
			return 1;
		}
		if (code_vcs_pack_build_envelope(type, payload, blob) != 0) return 1;
		return 0;
	}

	bool code_vcs_pack_has_object(const std::string &repo_dir, const std::string &oid)
	{
		unsigned long long offset = 0;
		bool found = false;

		if (repo_dir.empty() || !code_vcs_is_sha(oid)) return false;
		if (code_vcs_pack_lookup(repo_dir, oid, offset, found) != 0) return false;
		return found;
	}

	//------------------------------------------------------------------------------
	//Ccode_vcs_pack
	//------------------------------------------------------------------------------

	Ccode_vcs_pack::Ccode_vcs_pack()
	{
		this->my_init();
	}

	Ccode_vcs_pack::~Ccode_vcs_pack()
	{
	}

	int Ccode_vcs_pack::my_init(void *p)
	{
		(void)p;
		this->name = "Ccode_vcs_pack";
		this->alias = "code_vcs_pack";
		this->cwd.clear();
		this->repo_root.clear();
		this->repo_dir.clear();
		return 0;
	}

	std::string Ccode_vcs_pack::pack_path() const
	{
		return code_vcs_pack_path_of(this->repo_dir);
	}

	std::string Ccode_vcs_pack::index_path() const
	{
		return code_vcs_pack_index_path_of(this->repo_dir);
	}

	//vcs pack [--prune]: every loose object (plus the objects already stored in the existing
	//single pack) is written into objects.pack + objects.pack.idx in one atomic-ish pass;
	//--prune deletes the packed loose files and the now empty fan directories afterwards
	int Ccode_vcs_pack::cmd_pack(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::string pack_path;
		std::string idx_path;
		std::vector<std::string> oids;
		std::vector<std::string> paths;
		std::vector<std::string> fan_dirs;
		std::vector<code_vcs_pack_entry> old_entries;
		std::vector<code_vcs_pack_entry> new_entries;
		std::vector<code_vcs_pack_entry> merged_entries;
		std::vector<code_vcs_pack_new_object> new_objects;
		std::string err;
		std::string tmp_pack;
		std::string tmp_idx;
		unsigned long long old_size = 0;
		unsigned long long old_records = 0;
		unsigned long long old_objects = 0;
		unsigned long long pack_bytes = 0;
		bool has_old = false;
		bool prune = false;
		size_t i;

		for (i = 1; i < args.size(); ++i)
		{
			if (args[i] == "--prune")
			{
				prune = true;
			}
			else if (!args[i].empty() && args[i][0] == '-')
			{
				code_vcs_error("unknown option: " + args[i]);
				code_vcs_error("usage: pack [--prune]");
				return 1;
			}
			else
			{
				code_vcs_error("usage: pack [--prune]");
				return 1;
			}
		}
		if (!vcs.find_repo())
		{
			code_vcs_error("not a repository (no .code directory from " + vcs.cwd + ")");
			return 1;
		}
		pack_path = this->pack_path();
		idx_path = this->index_path();
		if (code_vcs_pack_list_loose(this->repo_dir, oids, paths, fan_dirs, err) != 0)
		{
			code_vcs_error(err);
			return 1;
		}
		if (oids.empty())
		{
			code_vcs_error("no objects to pack");
			return 1;
		}
		if (code_vcs_file_exists(pack_path) || code_vcs_file_exists(idx_path))
		{
			FILE *old_fp = nullptr;
			std::string verify_err;

			if (!code_vcs_file_exists(pack_path) || !code_vcs_file_exists(idx_path))
			{
				code_vcs_error("corrupt pack: index missing");
				return 1;
			}
			if (code_vcs_pack_verify_file(this->repo_dir, &old_entries, old_objects,
				verify_err) != 0)
			{
				code_vcs_error("corrupt pack: " + verify_err);
				return 1;
			}
			if (code_vcs_pack_open_read(pack_path, old_fp, old_size, err) != 0)
			{
				code_vcs_error(err);
				return 1;
			}
			fclose(old_fp);
			old_records = old_size - (unsigned long long)CODE_VCS_PACK_HEADER -
				(unsigned long long)CODE_VCS_PACK_TRAILER;
			has_old = true;
		}
		for (i = 0; i < oids.size(); ++i)
		{
			std::vector<unsigned char> blob;
			std::vector<unsigned char> payload;
			std::string type_name;
			unsigned long long payload_size = 0;
			size_t payload_offset = 0;
			unsigned int type = 0;
			int ret;

			if (has_old && code_vcs_pack_entry_find(old_entries, oids[i])) continue;
			ret = vcs.odb.read_file(paths[i], blob, CODE_VCS_MAX_FILE + CODE_VCS_MAX_HEADER);
			if (ret == 1)
			{
				code_vcs_error("object too large: " + oids[i]);
				return 1;
			}
			if (ret != 0)
			{
				code_vcs_error("can not read loose object: " + oids[i]);
				return 1;
			}
			if (code_vcs_parse_header(blob, type_name, payload_size, payload_offset) != 0)
			{
				code_vcs_error("corrupt object: " + oids[i] + ": invalid object header");
				return 1;
			}
			if (code_vcs_pack_type_value(type_name, type) != 0)
			{
				code_vcs_error("corrupt object: " + oids[i] + ": invalid object type");
				return 1;
			}
			new_objects.resize(new_objects.size() + 1);
			new_objects.back().oid = oids[i];
			new_objects.back().type = type;
			payload.assign(blob.begin() + payload_offset, blob.end());
			new_objects.back().payload.swap(payload);
		}
		if (code_vcs_pack_write_pack_temp(this->repo_dir, has_old, pack_path, old_records,
			(unsigned int)old_entries.size(), new_objects, new_entries, tmp_pack, pack_bytes,
			err) != 0)
		{
			code_vcs_error(err);
			return 1;
		}
		merged_entries = old_entries;
		merged_entries.insert(merged_entries.end(), new_entries.begin(), new_entries.end());
		if (code_vcs_pack_write_index_temp(this->repo_dir, merged_entries, tmp_idx, err) != 0)
		{
			code_vcs_error(err);
			remove(tmp_pack.c_str());
			return 1;
		}
		if (code_vcs_rename_replace(tmp_pack, pack_path) != 0)
		{
			code_vcs_error("can not rename temporary pack to: " + pack_path);
			remove(tmp_pack.c_str());
			remove(tmp_idx.c_str());
			return 1;
		}
		if (code_vcs_rename_replace(tmp_idx, idx_path) != 0)
		{
			code_vcs_error("can not rename temporary pack index to: " + idx_path);
			remove(tmp_idx.c_str());
			return 1;
		}
		if (prune)
		{
			for (i = 0; i < paths.size(); ++i)
			{
				if (remove(paths[i].c_str()) != 0)
				{
					code_vcs_error("can not remove loose object: " + paths[i]);
					return 1;
				}
			}
			for (i = 0; i < fan_dirs.size(); ++i)
			{
				(void)code_vcs_pack_remove_dir(fan_dirs[i]);//fails while objects remain (ignored)
			}
		}
		printf("vcs_pack=ok objects=%llu bytes=%llu path=%s\n", (unsigned long long)merged_entries.size(),
			pack_bytes, pack_path.c_str());
		return 0;
	}

	//vcs unpack [--prune]: validate the pack, then write every indexed object back to its
	//loose shard (an identical loose file is kept, a different one is replaced); --prune
	//deletes objects.pack + objects.pack.idx after every object was written
	int Ccode_vcs_pack::cmd_unpack(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::string pack_path;
		std::string idx_path;
		std::vector<code_vcs_pack_entry> entries;
		std::string err;
		unsigned long long objects = 0;
		unsigned long long pack_size = 0;
		FILE *fp = nullptr;
		bool prune = false;
		size_t i;

		for (i = 1; i < args.size(); ++i)
		{
			if (args[i] == "--prune")
			{
				prune = true;
			}
			else if (!args[i].empty() && args[i][0] == '-')
			{
				code_vcs_error("unknown option: " + args[i]);
				code_vcs_error("usage: unpack [--prune]");
				return 1;
			}
			else
			{
				code_vcs_error("usage: unpack [--prune]");
				return 1;
			}
		}
		if (!vcs.find_repo())
		{
			code_vcs_error("not a repository (no .code directory from " + vcs.cwd + ")");
			return 1;
		}
		pack_path = this->pack_path();
		idx_path = this->index_path();
		if (!code_vcs_file_exists(pack_path))
		{
			code_vcs_error("pack not found: " + pack_path);
			return 1;
		}
		if (code_vcs_pack_verify_file(this->repo_dir, &entries, objects, err) != 0)
		{
			code_vcs_error("corrupt pack: " + err);
			return 1;
		}
		if (code_vcs_pack_open_read(pack_path, fp, pack_size, err) != 0)
		{
			code_vcs_error(err);
			return 1;
		}
		for (i = 0; i < entries.size(); ++i)
		{
			std::vector<unsigned char> raw_oid;
			std::vector<unsigned char> payload;
			std::vector<unsigned char> envelope;
			std::vector<unsigned char> old_blob;
			std::string loose;
			unsigned int type = 0;
			int ret;

			if (code_vcs_pack_read_record(fp, pack_size, entries[i].offset, raw_oid, type,
				payload, err) != 0)
			{
				fclose(fp);
				code_vcs_error("corrupt pack: record at " + entries[i].oid + ": " + err);
				return 1;
			}
			if (code_vcs_pack_build_envelope(type, payload, envelope) != 0)
			{
				fclose(fp);
				code_vcs_error("corrupt pack: object type invalid: " + entries[i].oid);
				return 1;
			}
			loose = vcs.odb.object_path(entries[i].oid);
			if (code_vcs_file_exists(loose))
			{
				ret = vcs.odb.read_file(loose, old_blob, CODE_VCS_MAX_FILE + CODE_VCS_MAX_HEADER);
				if (ret == 0 && old_blob == envelope) continue;
				if (remove(loose.c_str()) != 0)
				{
					fclose(fp);
					code_vcs_error("can not replace loose object: " + loose);
					return 1;
				}
			}
			if (vcs.odb.store_object(entries[i].oid, envelope) != 0)
			{
				fclose(fp);
				return 1;
			}
		}
		fclose(fp);
		if (prune)
		{
			if (remove(pack_path.c_str()) != 0)
			{
				code_vcs_error("can not remove pack: " + pack_path);
				return 1;
			}
			if (remove(idx_path.c_str()) != 0)
			{
				code_vcs_error("can not remove pack index: " + idx_path);
				return 1;
			}
		}
		printf("vcs_unpack=ok objects=%llu\n", objects);
		return 0;
	}

	//vcs verify [--pack]: without --pack every loose object name is recomputed; with --pack
	//the container header/index/offsets/records/envelope hashes/trailer are checked
	int Ccode_vcs_pack::cmd_verify(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::string pack_path;
		std::vector<std::string> oids;
		std::vector<std::string> paths;
		std::vector<std::string> fan_dirs;
		std::string err;
		bool use_pack = false;
		size_t i;

		for (i = 1; i < args.size(); ++i)
		{
			if (args[i] == "--pack")
			{
				use_pack = true;
			}
			else if (!args[i].empty() && args[i][0] == '-')
			{
				code_vcs_error("unknown option: " + args[i]);
				code_vcs_error("usage: verify [--pack]");
				return 1;
			}
			else
			{
				code_vcs_error("usage: verify [--pack]");
				return 1;
			}
		}
		if (!vcs.find_repo())
		{
			code_vcs_error("not a repository (no .code directory from " + vcs.cwd + ")");
			return 1;
		}
		pack_path = this->pack_path();
		if (use_pack)
		{
			unsigned long long objects = 0;

			if (!code_vcs_file_exists(pack_path))
			{
				code_vcs_error("pack not found: " + pack_path);
				return 1;
			}
			if (code_vcs_pack_verify_file(this->repo_dir, nullptr, objects, err) != 0)
			{
				code_vcs_error("corrupt pack: " + err);
				return 1;
			}
			printf("vcs_verify=ok objects=%llu source=pack\n", objects);
			return 0;
		}
		if (code_vcs_pack_list_loose(this->repo_dir, oids, paths, fan_dirs, err) != 0)
		{
			code_vcs_error(err);
			return 1;
		}
		for (i = 0; i < oids.size(); ++i)
		{
			std::vector<unsigned char> blob;
			std::string type_name;
			std::string hex;
			unsigned long long payload_size = 0;
			size_t payload_offset = 0;
			int ret;

			ret = vcs.odb.read_file(paths[i], blob, CODE_VCS_MAX_FILE + CODE_VCS_MAX_HEADER);
			if (ret == 1)
			{
				code_vcs_error("corrupt object: " + oids[i] + ": object too large");
				return 1;
			}
			if (ret != 0)
			{
				code_vcs_error("can not read loose object: " + oids[i]);
				return 1;
			}
			if (code_vcs_parse_header(blob, type_name, payload_size, payload_offset) != 0)
			{
				code_vcs_error("corrupt object: " + oids[i] + ": invalid object header");
				return 1;
			}
			{
				unsigned int type = 0;

				if (code_vcs_pack_type_value(type_name, type) != 0)
				{
					code_vcs_error("corrupt object: " + oids[i] + ": invalid object type");
					return 1;
				}
			}
			if (code_vcs_pack_sha256_bytes(blob, hex, err) != 0)
			{
				code_vcs_error("can not hash object: " + oids[i] + ": " + err);
				return 1;
			}
			if (hex != oids[i])
			{
				code_vcs_error("corrupt object: " + oids[i] + ": checksum mismatch");
				return 1;
			}
		}
		printf("vcs_verify=ok objects=%llu source=loose\n", (unsigned long long)oids.size());
		return 0;
	}
}

#ifndef CODE_VCS_PACK_TEST
#define CODE_VCS_PACK_TEST 0//1
#endif

#if CODE_VCS_PACK_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	return 0;
}
#endif
