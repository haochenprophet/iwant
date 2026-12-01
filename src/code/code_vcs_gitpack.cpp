#include "code_vcs_gitpack.h"
#include "code_vcs.h"
#include "code_vcs_pack.h"

#include <algorithm>
#include <map>
#include <set>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#if WINDOWS_OS
#include <windows.h>//P144: GetFileAttributesExA of a materialized work tree file
#endif
#if LINUX_OS
#include <sys/stat.h>//chmod of an exported 100755 work tree file + P144 stat()
#endif

//git pack/index constants (a git repository is the SHA-1 world; .code objects are SHA-256)
#define CODE_VCS_GITPACK_IDX_MAGIC "\377tOc"//bytes FF 74 4F 63
#define CODE_VCS_GITPACK_IDX_VERSION 2u
#define CODE_VCS_GITPACK_PACK_MAGIC "PACK"
#define CODE_VCS_GITPACK_PACK_VERSION 2u//layout used by every git release
#define CODE_VCS_GITPACK_PACK_VERSION_3 3u//same per object layout, tolerated on read
#define CODE_VCS_GITPACK_SHA1_SIZE 20
#define CODE_VCS_GITPACK_SHA1_HEX 40//SHA-1 object name width as text
#define CODE_VCS_GITPACK_SHA256_SIZE 32
#define CODE_VCS_GITPACK_SHA256_HEX 64//SHA-256 object name width as text
#define CODE_VCS_GITPACK_FANOUT 256
#define CODE_VCS_GITPACK_IDX_HEADER (8u + 4u * CODE_VCS_GITPACK_FANOUT)//magic + version + fan-out
#define CODE_VCS_GITPACK_TRAILER (2u * CODE_VCS_GITPACK_SHA1_SIZE)//pack checksum + index checksum
#define CODE_VCS_GITPACK_OFFSET_LARGE 0x80000000u//32 bit offset entry: use the 64 bit table
#define CODE_VCS_GITPACK_PACK_HEADER 12u//"PACK" + u32 be version + u32 be object count
#define CODE_VCS_GITPACK_PACK_TRAILER CODE_VCS_GITPACK_SHA1_SIZE//SHA-1 of every preceding pack byte
#define CODE_VCS_GITPACK_MAX_PACK ((size_t)(512 * 1024 * 1024))//one .pack file decoded in memory
#define CODE_VCS_GITPACK_MAX_OBJECT ((size_t)CODE_VCS_MAX_FILE)//one translated payload (64 MiB)
#define CODE_VCS_GITPACK_MAX_TOTAL ((size_t)(1024 * 1024 * 1024))//decoded bytes of one import
#define CODE_VCS_GITPACK_MAX_DELTA_DEPTH 1024
#define CODE_VCS_GITPACK_MAX_TAG_PEEL 16//annotated tag chain depth a packed-refs peel walks
#define CODE_VCS_GITPACK_TYPE_COMMIT 1u
#define CODE_VCS_GITPACK_TYPE_TREE 2u
#define CODE_VCS_GITPACK_TYPE_BLOB 3u
#define CODE_VCS_GITPACK_TYPE_TAG 4u
#define CODE_VCS_GITPACK_TYPE_OFS_DELTA 6u
#define CODE_VCS_GITPACK_TYPE_REF_DELTA 7u
#define CODE_VCS_GITPACK_HEAD_LINE "ref: "//symbolic .git/HEAD prefix
#define CODE_VCS_GITPACK_IMPORTED_HEAD "imported/HEAD"//.code/imported/HEAD relative path
#define CODE_VCS_GITPACK_IMPORT_MAP "import.map"//.code/import.map relative path

namespace n_code_vcs {

	//------------------------------------------------------------------------------
	//small text/number helpers
	//------------------------------------------------------------------------------

	static std::string code_vcs_gitpack_num(unsigned long long value)
	{
		char buf[32];
		int n = snprintf(buf, sizeof(buf), "%llu", value);

		if (n < 0 || (size_t)n >= sizeof(buf)) return std::string("?");
		return std::string(buf, (size_t)n);
	}

	static int code_vcs_gitpack_hex_value(char c)
	{
		if (c >= '0' && c <= '9') return c - '0';
		if (c >= 'a' && c <= 'f') return c - 'a' + 10;
		if (c >= 'A' && c <= 'F') return c - 'A' + 10;
		return -1;
	}

	static bool code_vcs_gitpack_hex_ok_raw(const unsigned char *data, size_t size)
	{
		size_t i;

		for (i = 0; i < size; ++i)
		{
			if (code_vcs_gitpack_hex_value((char)data[i]) < 0) return false;
		}
		return true;
	}

	static bool code_vcs_gitpack_hex_ok(const std::string &text, size_t size)
	{
		if (text.size() != size) return false;
		return code_vcs_gitpack_hex_ok_raw((const unsigned char *)text.data(), text.size());
	}

	static std::string code_vcs_gitpack_hex_text(const unsigned char *data, size_t size)
	{
		static const char digits[] = "0123456789abcdef";
		std::string out;
		size_t i;

		out.resize(size * 2);
		for (i = 0; i < size; ++i)
		{
			out[i * 2] = digits[(data[i] >> 4) & 0x0f];
			out[i * 2 + 1] = digits[data[i] & 0x0f];
		}
		return out;
	}

	static unsigned int code_vcs_gitpack_get_be32(const unsigned char *p)
	{
		return ((unsigned int)p[0] << 24) | ((unsigned int)p[1] << 16) |
			((unsigned int)p[2] << 8) | (unsigned int)p[3];
	}

	static unsigned long long code_vcs_gitpack_get_be64(const unsigned char *p)
	{
		return ((unsigned long long)code_vcs_gitpack_get_be32(p) << 32) |
			(unsigned long long)code_vcs_gitpack_get_be32(p + 4);
	}

	static int code_vcs_gitpack_fail(std::string &err, const std::string &detail)
	{
		err = detail;
		return 1;
	}

	//one .git ref (loose refs override packed-refs); heads/tags never keep the "refs/..." prefix
	struct code_vcs_gitpack_refs
	{
		std::map<std::string, std::string> heads;//branch name -> 40 hex sha1
		std::map<std::string, std::string> tags;//tag name -> 40 hex sha1
		std::string head_ref;//branch name when .git/HEAD is symbolic, empty otherwise
		std::string head_sha1;//40 hex sha1 when .git/HEAD is detached, empty otherwise
	};

	//sha1 -> sha256 translation result and its recursion state
	struct code_vcs_gitpack_translation
	{
		std::string sha256;//64 lowercase hex, empty while the object is being translated
		int state;//0 untranslated / 1 translating / 2 translated
	};

	//one parsed "refs/..." project of the git side
	struct code_vcs_gitpack_object_ref
	{
		size_t pack;
		size_t entry;
	};

	//one parsed .idx v2 entry (idx order: sha1 ascending)
	struct code_vcs_gitpack_index_entry
	{
		std::string sha1;//40 lowercase hex
		unsigned int crc;//CRC32 of the pack entry bytes (varint header + zlib stream)
		unsigned long long offset;//offset of the type/size byte inside the .pack
	};

	//one parsed .pack entry (offset order inside the pack)
	struct code_vcs_gitpack_entry
	{
		std::string sha1;
		unsigned int crc;
		unsigned long long offset;
		unsigned long long data_offset;//first byte after the type/size/base header
		unsigned long long data_end;//first byte of the next entry (or pack size - 20)
		unsigned long long size;//declared (delta) payload size
		int type;//pack type: 1..4, 6 = OFS_DELTA, 7 = REF_DELTA
		unsigned long long base_offset;//OFS_DELTA base offset (0 otherwise)
		std::string base_sha1;//REF_DELTA base object name (empty otherwise)
		int state;//0 unresolved / 1 resolving / 2 resolved
		int object_type;//final git type 1..4
		std::vector<unsigned char> payload;//resolved payload (delta already applied)
	};

	struct code_vcs_gitpack_pack
	{
		std::string idx_path;
		std::string pack_path;
		std::vector<unsigned char> bytes;//whole .pack file (without nothing stripped)
		std::vector<code_vcs_gitpack_entry> entries;//offset ascending
	};

	//everything the import needs about the parsed git side
	struct code_vcs_gitpack_context
	{
		Ccode_vcs_pack *inflater;//shared RFC1950 decoder (Ccode_vcs_pack::inflate_zlib)
		std::vector<code_vcs_gitpack_pack> packs;
		std::map<std::string, code_vcs_gitpack_object_ref> objects;//sha1 -> first (pack,entry)
		unsigned long long total_pack_bytes;
		unsigned long long total_payload_bytes;
	};

	//one "tree " / "parent " / tag "object " object name inside a payload
	struct code_vcs_gitpack_oid_span
	{
		size_t offset;//offset of the 40 hex object name inside the payload
		std::string sha1;//40 lowercase hex
	};

	//one parsed tree entry ("<mode> <name>\0<20 byte oid>")
	struct code_vcs_gitpack_tree_item
	{
		std::string mode;//mode text as stored by git ("100644", "100755", "40000", ...)
		std::string name;
		std::string sha1;
	};

	//P127: one parsed .code tree entry ("<mode> <name>\0<32 byte sha256 oid>")
	struct code_vcs_gitpack_native_tree_item
	{
		std::string mode;//mode text as stored by .code ("100644", "40000", ...)
		std::string name;
		std::string sha256;//64 lowercase hex
	};

	//P127: one 64 hex object name ("tree " / "parent " / tag "object" line) of a .code payload
	struct code_vcs_gitpack_native_oid_span
	{
		size_t offset;//offset of the 64 hex object name inside the payload
		std::string sha256;//64 lowercase hex
	};

	//P127: one object of the reverse export (sha256 source -> sha1 git object)
	struct code_vcs_gitpack_export_entry
	{
		int state;//0 untranslated / 1 translating / 2 translated
		int type;//git object type 1..4
		std::string sha1;//40 lowercase hex once translated
		std::vector<unsigned char> payload;//translated payload, written in the second phase
	};

	//P127: everything the export needs while translating the .code history back to git
	struct code_vcs_gitpack_export_context
	{
		Ccode_vcs_odb *odb;//source .code object store (loose first, pack fallback)
		Ccode_vcs_pack *deflater;//shared RFC1950 encoder (Ccode_vcs_pack::deflate_zlib)
		std::map<std::string, code_vcs_gitpack_export_entry> objects;//sha256 -> entry
		unsigned long long total_payload_bytes;//translated payload bytes (1 GiB guard)
		unsigned long long written;//git object files actually created
	};

	//P128: one file of the exported HEAD commit tree: a DIRC index entry and, with
	//--worktree, one materialized regular file (directories never enter this list)
	struct code_vcs_gitpack_export_file
	{
		std::string path;//'/'-separated full path relative to the work tree root
		std::string mode;//tree mode text as stored by .code ("100644", "100755", "120000", ...)
		unsigned int index_mode;//git index mode: 0100644 / 0100755 / 0120000 / 0160000
		std::string sha1;//40 lowercase hex git object name (the index entry object name)
		std::string sha256;//64 lowercase hex .code object name (work tree blob payload source)
		code_vcs_index_stat stat;//P144: DIRC stat cache of the materialized file; zero
			//without --worktree and with --no-stat (the P128 byte compatible default)
	};

	//------------------------------------------------------------------------------
	//SHA-256 / SHA-1 / CRC32 (self-contained: the .code object identity is SHA-256 while a
	//git pack index and pack trailer are SHA-1, so the translation layer owns both hashes)
	//------------------------------------------------------------------------------

	struct code_vcs_gitpack_sha256_ctx
	{
		unsigned int h[8];
		unsigned long long total;//bytes
		unsigned char buffer[64];
		size_t buffered;
	};

	static const unsigned int code_vcs_gitpack_sha256_k[64] =
	{
		0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u,
		0x923f82a4u, 0xab1c5ed5u, 0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
		0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u, 0xe49b69c1u, 0xefbe4786u,
		0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
		0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u,
		0x06ca6351u, 0x14292967u, 0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
		0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u, 0xa2bfe8a1u, 0xa81a664bu,
		0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
		0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au,
		0x5b9cca4fu, 0x682e6ff3u, 0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
		0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
	};

	static unsigned int code_vcs_gitpack_rotr32(unsigned int value, unsigned int bits)
	{
		return (value >> bits) | (value << (32 - bits));
	}

	static unsigned int code_vcs_gitpack_rotl32(unsigned int value, unsigned int bits)
	{
		return (value << bits) | (value >> (32 - bits));
	}

	static void code_vcs_gitpack_sha256_init(code_vcs_gitpack_sha256_ctx &ctx)
	{
		ctx.h[0] = 0x6a09e667u;
		ctx.h[1] = 0xbb67ae85u;
		ctx.h[2] = 0x3c6ef372u;
		ctx.h[3] = 0xa54ff53au;
		ctx.h[4] = 0x510e527fu;
		ctx.h[5] = 0x9b05688cu;
		ctx.h[6] = 0x1f83d9abu;
		ctx.h[7] = 0x5be0cd19u;
		ctx.total = 0;
		ctx.buffered = 0;
	}

	static void code_vcs_gitpack_sha256_block(code_vcs_gitpack_sha256_ctx &ctx,
		const unsigned char *p)
	{
		unsigned int w[64];
		unsigned int a, b, c, d, e, f, g, h, s0, s1, t1, t2;
		size_t i;

		for (i = 0; i < 16; ++i) w[i] = code_vcs_gitpack_get_be32(p + 4 * i);
		for (i = 16; i < 64; ++i)
		{
			s0 = code_vcs_gitpack_rotr32(w[i - 15], 7) ^
				code_vcs_gitpack_rotr32(w[i - 15], 18) ^ (w[i - 15] >> 3);
			s1 = code_vcs_gitpack_rotr32(w[i - 2], 17) ^
				code_vcs_gitpack_rotr32(w[i - 2], 19) ^ (w[i - 2] >> 10);
			w[i] = w[i - 16] + s0 + w[i - 7] + s1;
		}
		a = ctx.h[0]; b = ctx.h[1]; c = ctx.h[2]; d = ctx.h[3];
		e = ctx.h[4]; f = ctx.h[5]; g = ctx.h[6]; h = ctx.h[7];
		for (i = 0; i < 64; ++i)
		{
			s1 = code_vcs_gitpack_rotr32(e, 6) ^ code_vcs_gitpack_rotr32(e, 11) ^
				code_vcs_gitpack_rotr32(e, 25);
			t1 = h + s1 + ((e & f) ^ ((~e) & g)) + code_vcs_gitpack_sha256_k[i] + w[i];
			s0 = code_vcs_gitpack_rotr32(a, 2) ^ code_vcs_gitpack_rotr32(a, 13) ^
				code_vcs_gitpack_rotr32(a, 22);
			t2 = s0 + ((a & b) ^ (a & c) ^ (b & c));
			h = g; g = f; f = e; e = d + t1;
			d = c; c = b; b = a; a = t1 + t2;
		}
		ctx.h[0] += a; ctx.h[1] += b; ctx.h[2] += c; ctx.h[3] += d;
		ctx.h[4] += e; ctx.h[5] += f; ctx.h[6] += g; ctx.h[7] += h;
	}

	static void code_vcs_gitpack_sha256_update(code_vcs_gitpack_sha256_ctx &ctx,
		const unsigned char *data, size_t size)
	{
		size_t pos = 0;

		ctx.total += (unsigned long long)size;
		while (pos < size)
		{
			size_t space = sizeof(ctx.buffer) - ctx.buffered;
			size_t take = (size - pos) < space ? (size - pos) : space;

			memcpy(ctx.buffer + ctx.buffered, data + pos, take);
			ctx.buffered += take;
			pos += take;
			if (ctx.buffered == sizeof(ctx.buffer))
			{
				code_vcs_gitpack_sha256_block(ctx, ctx.buffer);
				ctx.buffered = 0;
			}
		}
	}

	static void code_vcs_gitpack_sha256_final(code_vcs_gitpack_sha256_ctx &ctx,
		unsigned char out[CODE_VCS_GITPACK_SHA256_SIZE])
	{
		unsigned char pad[72];
		unsigned long long bits = ctx.total * 8;
		size_t pad_len;
		size_t i;

		memset(pad, 0, sizeof(pad));
		pad[0] = 0x80;
		pad_len = (ctx.buffered < 56) ? (56 - ctx.buffered) : (120 - ctx.buffered);
		for (i = 0; i < 8; ++i)
		{
			pad[pad_len + i] = (unsigned char)((bits >> (56 - 8 * i)) & 0xff);
		}
		code_vcs_gitpack_sha256_update(ctx, pad, pad_len + 8);
		for (i = 0; i < 8; ++i)
		{
			out[i * 4] = (unsigned char)((ctx.h[i] >> 24) & 0xff);
			out[i * 4 + 1] = (unsigned char)((ctx.h[i] >> 16) & 0xff);
			out[i * 4 + 2] = (unsigned char)((ctx.h[i] >> 8) & 0xff);
			out[i * 4 + 3] = (unsigned char)(ctx.h[i] & 0xff);
		}
	}

	//SHA-256 over one in-memory buffer ("<type> <size>\0<payload>" is hashed the same way)
	static std::string code_vcs_gitpack_sha256_hex(const unsigned char *data, size_t size)
	{
		code_vcs_gitpack_sha256_ctx ctx;
		unsigned char digest[CODE_VCS_GITPACK_SHA256_SIZE];

		code_vcs_gitpack_sha256_init(ctx);
		code_vcs_gitpack_sha256_update(ctx, data, size);
		code_vcs_gitpack_sha256_final(ctx, digest);
		return code_vcs_gitpack_hex_text(digest, sizeof(digest));
	}

	struct code_vcs_gitpack_sha1_ctx
	{
		unsigned int h[5];
		unsigned long long total;//bytes
		unsigned char buffer[64];
		size_t buffered;
	};

	static void code_vcs_gitpack_sha1_init(code_vcs_gitpack_sha1_ctx &ctx)
	{
		ctx.h[0] = 0x67452301u;
		ctx.h[1] = 0xefcdab89u;
		ctx.h[2] = 0x98badcfeu;
		ctx.h[3] = 0x10325476u;
		ctx.h[4] = 0xc3d2e1f0u;
		ctx.total = 0;
		ctx.buffered = 0;
	}

	static void code_vcs_gitpack_sha1_block(code_vcs_gitpack_sha1_ctx &ctx,
		const unsigned char *p)
	{
		unsigned int w[80];
		unsigned int a, b, c, d, e, f, k, temp;
		size_t i;

		for (i = 0; i < 16; ++i) w[i] = code_vcs_gitpack_get_be32(p + 4 * i);
		for (i = 16; i < 80; ++i)
		{
			w[i] = code_vcs_gitpack_rotl32(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
		}
		a = ctx.h[0]; b = ctx.h[1]; c = ctx.h[2]; d = ctx.h[3]; e = ctx.h[4];
		for (i = 0; i < 80; ++i)
		{
			if (i < 20)
			{
				f = (b & c) | ((~b) & d);
				k = 0x5a827999u;
			}
			else if (i < 40)
			{
				f = b ^ c ^ d;
				k = 0x6ed9eba1u;
			}
			else if (i < 60)
			{
				f = (b & c) | (b & d) | (c & d);
				k = 0x8f1bbcdcu;
			}
			else
			{
				f = b ^ c ^ d;
				k = 0xca62c1d6u;
			}
			temp = code_vcs_gitpack_rotl32(a, 5) + f + e + k + w[i];
			e = d; d = c; c = code_vcs_gitpack_rotl32(b, 30); b = a; a = temp;
		}
		ctx.h[0] += a; ctx.h[1] += b; ctx.h[2] += c; ctx.h[3] += d; ctx.h[4] += e;
	}

	static void code_vcs_gitpack_sha1_update(code_vcs_gitpack_sha1_ctx &ctx,
		const unsigned char *data, size_t size)
	{
		size_t pos = 0;

		ctx.total += (unsigned long long)size;
		while (pos < size)
		{
			size_t space = sizeof(ctx.buffer) - ctx.buffered;
			size_t take = (size - pos) < space ? (size - pos) : space;

			memcpy(ctx.buffer + ctx.buffered, data + pos, take);
			ctx.buffered += take;
			pos += take;
			if (ctx.buffered == sizeof(ctx.buffer))
			{
				code_vcs_gitpack_sha1_block(ctx, ctx.buffer);
				ctx.buffered = 0;
			}
		}
	}

	static void code_vcs_gitpack_sha1_final(code_vcs_gitpack_sha1_ctx &ctx,
		unsigned char out[CODE_VCS_GITPACK_SHA1_SIZE])
	{
		unsigned char pad[72];
		unsigned long long bits = ctx.total * 8;
		size_t pad_len;
		size_t i;

		memset(pad, 0, sizeof(pad));
		pad[0] = 0x80;
		pad_len = (ctx.buffered < 56) ? (56 - ctx.buffered) : (120 - ctx.buffered);
		for (i = 0; i < 8; ++i)
		{
			pad[pad_len + i] = (unsigned char)((bits >> (56 - 8 * i)) & 0xff);
		}
		code_vcs_gitpack_sha1_update(ctx, pad, pad_len + 8);
		for (i = 0; i < 5; ++i)
		{
			out[i * 4] = (unsigned char)((ctx.h[i] >> 24) & 0xff);
			out[i * 4 + 1] = (unsigned char)((ctx.h[i] >> 16) & 0xff);
			out[i * 4 + 2] = (unsigned char)((ctx.h[i] >> 8) & 0xff);
			out[i * 4 + 3] = (unsigned char)(ctx.h[i] & 0xff);
		}
	}

	static void code_vcs_gitpack_sha1(const unsigned char *data, size_t size,
		unsigned char out[CODE_VCS_GITPACK_SHA1_SIZE])
	{
		code_vcs_gitpack_sha1_ctx ctx;

		code_vcs_gitpack_sha1_init(ctx);
		code_vcs_gitpack_sha1_update(ctx, data, size);
		code_vcs_gitpack_sha1_final(ctx, out);
	}

	//standard CRC-32 (IEEE 802.3, reflected, init/final xor 0xffffffff) used by a git idx
	static unsigned int code_vcs_gitpack_crc32(const unsigned char *data, size_t size)
	{
		static unsigned int table[256];
		static int ready = 0;
		unsigned int crc = 0xffffffffu;
		size_t i;

		if (!ready)
		{
			unsigned int c;
			int n, k;

			for (n = 0; n < 256; ++n)
			{
				c = (unsigned int)n;
				for (k = 0; k < 8; ++k)
				{
					c = (c & 1) ? (0xedb88320u ^ (c >> 1)) : (c >> 1);
				}
				table[n] = c;
			}
			ready = 1;
		}
		for (i = 0; i < size; ++i) crc = table[(crc ^ data[i]) & 0xff] ^ (crc >> 8);
		return crc ^ 0xffffffffu;
	}

	//------------------------------------------------------------------------------
	//small file helpers (refs and HEAD are tiny text files; the pack/index/map go through
	//the odb read_file helper)
	//------------------------------------------------------------------------------

	static int code_vcs_gitpack_read_text_file(const std::string &path, std::string &text,
		size_t max_size)
	{
		FILE *fp;
		char buf[4096];
		size_t n;

		text.clear();
		fp = fopen(path.c_str(), "rb");
		if (!fp) return -1;
		while ((n = fread(buf, 1, sizeof(buf), fp)) > 0)
		{
			if (text.size() + n > max_size)
			{
				fclose(fp);
				return 1;
			}
			text.append(buf, n);
		}
		if (ferror(fp))
		{
			fclose(fp);
			return -1;
		}
		if (fclose(fp) != 0) return -1;
		return 0;
	}

	//------------------------------------------------------------------------------
	//git payload structure helpers (shared by the pre-write validation and the translation)
	//------------------------------------------------------------------------------

	//parse a tree payload "<mode> <name>\0<20 byte oid>"...; the mode text and name are
	//kept verbatim, only the object name is later replaced by the mapped 32 byte one
	static int code_vcs_gitpack_parse_tree(const std::vector<unsigned char> &payload,
		std::vector<code_vcs_gitpack_tree_item> &items, std::string &err)
	{
		size_t pos = 0;

		items.clear();
		err.clear();
		while (pos < payload.size())
		{
			size_t space = pos;
			size_t nul;
			size_t mode_len;
			size_t i;
			code_vcs_gitpack_tree_item item;

			while (space < payload.size() && payload[space] != ' ') ++space;
			if (space >= payload.size())
			{
				return code_vcs_gitpack_fail(err, "tree entry mode is not terminated by a space");
			}
			mode_len = space - pos;
			if (mode_len == 0 || mode_len > 6)
			{
				return code_vcs_gitpack_fail(err, "invalid tree entry mode length");
			}
			for (i = pos; i < space; ++i)
			{
				if (payload[i] < '0' || payload[i] > '7')
				{
					return code_vcs_gitpack_fail(err, "invalid tree entry mode text");
				}
			}
			nul = space + 1;
			while (nul < payload.size() && payload[nul] != 0) ++nul;
			if (nul >= payload.size())
			{
				return code_vcs_gitpack_fail(err, "tree entry name is not NUL-terminated");
			}
			if (nul == space + 1)
			{
				return code_vcs_gitpack_fail(err, "tree entry has an empty name");
			}
			if (payload.size() - nul - 1 < CODE_VCS_GITPACK_SHA1_SIZE)
			{
				return code_vcs_gitpack_fail(err, "truncated tree entry object name");
			}
			item.mode.assign((const char *)&payload[pos], mode_len);
			item.name.assign((const char *)&payload[space + 1], nul - space - 1);
			if (item.name.find('/') != std::string::npos)
			{
				return code_vcs_gitpack_fail(err, "tree entry name contains '/'");
			}
			item.sha1 = code_vcs_gitpack_hex_text(&payload[nul + 1],
				CODE_VCS_GITPACK_SHA1_SIZE);
			items.push_back(item);
			pos = nul + 1 + CODE_VCS_GITPACK_SHA1_SIZE;
		}
		return 0;
	}

	//parse the commit header: one "tree <40 hex>" line, zero or more "parent <40 hex>" lines,
	//every other header byte (author/committer/encoding/gpgsig continuation) and the whole
	//message are untouched; only the recorded oid spans are rewritten later
	static int code_vcs_gitpack_parse_commit(const std::vector<unsigned char> &payload,
		std::string &tree, std::vector<std::string> &parents,
		std::vector<code_vcs_gitpack_oid_span> &spans, std::string &err)
	{
		size_t pos = 0;

		tree.clear();
		parents.clear();
		spans.clear();
		err.clear();
		while (pos < payload.size())
		{
			size_t end = pos;
			size_t line_len;
			code_vcs_gitpack_oid_span span;

			while (end < payload.size() && payload[end] != '\n') ++end;
			line_len = end - pos;
			if (line_len == 0) break;//blank line: the message follows and is kept verbatim
			if (payload[pos] == ' ')
			{
				//continuation line of a multi line header (gpgsig): no object name here
				if (end >= payload.size()) break;
				pos = end + 1;
				continue;
			}
			if (line_len == 5 + CODE_VCS_GITPACK_SHA1_HEX &&
				memcmp(&payload[pos], "tree ", 5) == 0)
			{
				if (!tree.empty())
				{
					return code_vcs_gitpack_fail(err, "commit has more than one tree line");
				}
				if (!code_vcs_gitpack_hex_ok_raw(&payload[pos + 5],
					CODE_VCS_GITPACK_SHA1_HEX))
				{
					return code_vcs_gitpack_fail(err, "invalid commit tree object name");
				}
				tree = code_vcs_lower(std::string((const char *)&payload[pos + 5],
					CODE_VCS_GITPACK_SHA1_HEX));
				span.offset = pos + 5;
				span.sha1 = tree;
				spans.push_back(span);
			}
			else if (line_len == 7 + CODE_VCS_GITPACK_SHA1_HEX &&
				memcmp(&payload[pos], "parent ", 7) == 0)
			{
				if (!code_vcs_gitpack_hex_ok_raw(&payload[pos + 7],
					CODE_VCS_GITPACK_SHA1_HEX))
				{
					return code_vcs_gitpack_fail(err, "invalid commit parent object name");
				}
				span.offset = pos + 7;
				span.sha1 = code_vcs_lower(std::string((const char *)&payload[pos + 7],
					CODE_VCS_GITPACK_SHA1_HEX));
				parents.push_back(span.sha1);
				spans.push_back(span);
			}
			if (end >= payload.size()) break;
			pos = end + 1;
		}
		if (tree.empty()) return code_vcs_gitpack_fail(err, "commit has no tree line");
		return 0;
	}

	//parse an annotated tag header: "object <40 hex>" first, "type <name>" somewhere in the
	//header; every other tag byte and the signed message are kept verbatim
	static int code_vcs_gitpack_parse_tag(const std::vector<unsigned char> &payload,
		std::string &target, std::string &type,
		std::vector<code_vcs_gitpack_oid_span> &spans, std::string &err)
	{
		size_t pos = 0;
		bool first = true;

		target.clear();
		type.clear();
		spans.clear();
		err.clear();
		while (pos < payload.size())
		{
			size_t end = pos;
			size_t line_len;

			while (end < payload.size() && payload[end] != '\n') ++end;
			line_len = end - pos;
			if (line_len == 0) break;//blank line: the tag message follows verbatim
			if (first)
			{
				code_vcs_gitpack_oid_span span;

				if (line_len != 7 + CODE_VCS_GITPACK_SHA1_HEX ||
					memcmp(&payload[pos], "object ", 7) != 0)
				{
					return code_vcs_gitpack_fail(err,
						"tag payload does not start with an object line");
				}
				if (!code_vcs_gitpack_hex_ok_raw(&payload[pos + 7],
					CODE_VCS_GITPACK_SHA1_HEX))
				{
					return code_vcs_gitpack_fail(err, "invalid tag object name");
				}
				target = code_vcs_lower(std::string((const char *)&payload[pos + 7],
					CODE_VCS_GITPACK_SHA1_HEX));
				span.offset = pos + 7;
				span.sha1 = target;
				spans.push_back(span);
				first = false;
			}
			else if (line_len > 5 && memcmp(&payload[pos], "type ", 5) == 0)
			{
				type.assign((const char *)&payload[pos + 5], line_len - 5);
			}
			if (end >= payload.size()) break;
			pos = end + 1;
		}
		if (target.empty()) return code_vcs_gitpack_fail(err, "tag has no object line");
		if (type.empty()) return code_vcs_gitpack_fail(err, "tag has no type line");
		return 0;
	}

	static const char *code_vcs_gitpack_type_name(int type)
	{
		if (type == (int)CODE_VCS_GITPACK_TYPE_COMMIT) return "commit";
		if (type == (int)CODE_VCS_GITPACK_TYPE_TREE) return "tree";
		if (type == (int)CODE_VCS_GITPACK_TYPE_BLOB) return "blob";
		if (type == (int)CODE_VCS_GITPACK_TYPE_TAG) return "tag";
		return nullptr;
	}

	//build the .code object envelope "<type> <decimal payload size>\0<payload>"
	static int code_vcs_gitpack_build_envelope(int type,
		const std::vector<unsigned char> &payload, std::vector<unsigned char> &envelope)
	{
		const char *name = code_vcs_gitpack_type_name(type);
		char size_text[32];
		size_t name_len;
		size_t i;
		int n;

		if (!name) return 1;
		if (payload.size() > CODE_VCS_GITPACK_MAX_OBJECT) return 1;
		n = snprintf(size_text, sizeof(size_text), " %llu",
			(unsigned long long)payload.size());
		if (n < 0 || (size_t)n >= sizeof(size_text)) return 1;
		name_len = strlen(name);
		envelope.clear();
		envelope.reserve(name_len + (size_t)n + 1 + payload.size());
		for (i = 0; i < name_len; ++i) envelope.push_back((unsigned char)name[i]);
		for (i = 0; i < (size_t)n; ++i) envelope.push_back((unsigned char)size_text[i]);
		envelope.push_back(0);
		envelope.insert(envelope.end(), payload.begin(), payload.end());
		return 0;
	}

	//replace every recorded 40 hex object name by the mapped 64 hex SHA-256 object name (the
	//commit/tag payload stays text: the object name becomes a 64 character hex field)
	static int code_vcs_gitpack_rewrite_oids(const std::vector<unsigned char> &payload,
		const std::vector<code_vcs_gitpack_oid_span> &spans,
		const std::vector<std::string> &mapped, std::vector<unsigned char> &out,
		std::string &err)
	{
		size_t pos = 0;
		size_t i;

		err.clear();
		out.clear();
		if (spans.size() != mapped.size())
		{
			return code_vcs_gitpack_fail(err, "object name rewrite count mismatch");
		}
		out.reserve(payload.size() + spans.size() * 24);
		for (i = 0; i < spans.size(); ++i)
		{
			if (spans[i].offset < pos ||
				spans[i].offset + CODE_VCS_GITPACK_SHA1_HEX > payload.size())
			{
				return code_vcs_gitpack_fail(err, "object name rewrite span out of range");
			}
			if (!code_vcs_gitpack_hex_ok(mapped[i], CODE_VCS_GITPACK_SHA256_HEX))
			{
				return code_vcs_gitpack_fail(err, "invalid mapped SHA-256 object name");
			}
			out.insert(out.end(), payload.begin() + pos, payload.begin() + spans[i].offset);
			out.insert(out.end(), mapped[i].begin(), mapped[i].end());
			pos = spans[i].offset + CODE_VCS_GITPACK_SHA1_HEX;
		}
		out.insert(out.end(), payload.begin() + pos, payload.end());
		return 0;
	}

	//------------------------------------------------------------------------------
	//.idx v2 parser (SHA-1 names, CRC32 table, 32/64 bit offsets, two SHA-1 checksums)
	//------------------------------------------------------------------------------

	static int code_vcs_gitpack_load_index(Ccode_vcs_odb &odb, const std::string &path,
		std::vector<code_vcs_gitpack_index_entry> &entries, std::string &pack_sha1,
		std::string &err)
	{
		std::vector<unsigned char> data;
		unsigned char digest[CODE_VCS_GITPACK_SHA1_SIZE];
		size_t total;
		size_t count;
		size_t large;
		size_t fixed;
		size_t oid_base;
		size_t crc_base;
		size_t offset_base;
		size_t large_base;
		unsigned int version;
		size_t i;
		int ret;

		entries.clear();
		pack_sha1.clear();
		err.clear();
		ret = odb.read_file(path, data, CODE_VCS_GITPACK_MAX_PACK);
		if (ret == 1) return code_vcs_gitpack_fail(err, "git pack index too large: " + path);
		if (ret != 0) return code_vcs_gitpack_fail(err, "can not read git pack index: " + path);
		total = data.size();
		if (total < CODE_VCS_GITPACK_IDX_HEADER + CODE_VCS_GITPACK_TRAILER)
		{
			return code_vcs_gitpack_fail(err, "git pack index is too small: " + path);
		}
		if (memcmp(&data[0], CODE_VCS_GITPACK_IDX_MAGIC, 4) != 0)
		{
			return code_vcs_gitpack_fail(err, "invalid git pack index magic: " + path);
		}
		version = code_vcs_gitpack_get_be32(&data[4]);
		if (version != CODE_VCS_GITPACK_IDX_VERSION)
		{
			return code_vcs_gitpack_fail(err, "unsupported git pack index version: " +
				code_vcs_gitpack_num((unsigned long long)version));
		}
		code_vcs_gitpack_sha1(&data[0], total - CODE_VCS_GITPACK_SHA1_SIZE, digest);
		if (memcmp(digest, &data[total - CODE_VCS_GITPACK_SHA1_SIZE],
			CODE_VCS_GITPACK_SHA1_SIZE) != 0)
		{
			return code_vcs_gitpack_fail(err, "git pack index checksum mismatch: " + path);
		}
		count = (size_t)code_vcs_gitpack_get_be32(&data[4 + 4 * CODE_VCS_GITPACK_FANOUT]);
		if (count > (size_t)CODE_VCS_PACK_MAX_OBJECTS)
		{
			return code_vcs_gitpack_fail(err, "git pack index object count too large: " +
				code_vcs_gitpack_num((unsigned long long)count));
		}
		fixed = CODE_VCS_GITPACK_IDX_HEADER +
			count * (CODE_VCS_GITPACK_SHA1_SIZE + 8) + CODE_VCS_GITPACK_TRAILER;
		if (total < fixed || (total - fixed) % 8 != 0)
		{
			return code_vcs_gitpack_fail(err, "git pack index size does not match its object "
				"count: " + path);
		}
		large = (total - fixed) / 8;
		oid_base = CODE_VCS_GITPACK_IDX_HEADER;
		crc_base = oid_base + count * CODE_VCS_GITPACK_SHA1_SIZE;
		offset_base = crc_base + count * 4;
		large_base = offset_base + count * 4;
		entries.reserve(count);
		for (i = 0; i < count; ++i)
		{
			code_vcs_gitpack_index_entry entry;
			unsigned int crc;
			unsigned int offset32;

			entry.sha1 = code_vcs_gitpack_hex_text(&data[oid_base + i * 20],
				CODE_VCS_GITPACK_SHA1_SIZE);
			if (i > 0 && !(entries[i - 1].sha1 < entry.sha1))
			{
				return code_vcs_gitpack_fail(err,
					"git pack index object names are not strictly ascending");
			}
			crc = code_vcs_gitpack_get_be32(&data[crc_base + i * 4]);
			offset32 = code_vcs_gitpack_get_be32(&data[offset_base + i * 4]);
			if ((offset32 & CODE_VCS_GITPACK_OFFSET_LARGE) != 0)
			{
				size_t index = (size_t)(offset32 & ~CODE_VCS_GITPACK_OFFSET_LARGE);

				if (index >= large)
				{
					return code_vcs_gitpack_fail(err,
						"git pack index large offset out of range");
				}
				entry.offset = code_vcs_gitpack_get_be64(&data[large_base + index * 8]);
				if (entry.offset < (unsigned long long)CODE_VCS_GITPACK_OFFSET_LARGE)
				{
					return code_vcs_gitpack_fail(err,
						"git pack index large offset is not above 2 GiB");
				}
			}
			else
			{
				entry.offset = (unsigned long long)offset32;
			}
			entry.crc = crc;
			entries.push_back(entry);
		}
		//the fan-out table must be the cumulative count of object names by first byte
		{
			size_t seen = 0;
			size_t fan;

			for (fan = 0; fan < CODE_VCS_GITPACK_FANOUT; ++fan)
			{
				while (seen < count &&
					(unsigned int)((code_vcs_gitpack_hex_value(entries[seen].sha1[0]) << 4) |
						code_vcs_gitpack_hex_value(entries[seen].sha1[1])) <= fan)
				{
					++seen;
				}
				if ((size_t)code_vcs_gitpack_get_be32(
					&data[8 + 4 * fan]) != seen)
				{
					return code_vcs_gitpack_fail(err,
						"git pack index fan-out table mismatch");
				}
			}
		}
		pack_sha1 = code_vcs_gitpack_hex_text(&data[total - 2 * CODE_VCS_GITPACK_SHA1_SIZE],
			CODE_VCS_GITPACK_SHA1_SIZE);
		return 0;
	}

	//pack path of an index path: "<name>.idx" -> "<name>.pack"
	static std::string code_vcs_gitpack_pack_path_of(const std::string &idx_path)
	{
		if (idx_path.size() >= 4 &&
			code_vcs_lower(idx_path.substr(idx_path.size() - 4)) == ".idx")
		{
			return idx_path.substr(0, idx_path.size() - 4) + ".pack";
		}
		return idx_path + ".pack";
	}

	//decode the "<type/size varint>" header (and the delta base reference) of one pack entry
	static int code_vcs_gitpack_decode_entry(code_vcs_gitpack_pack &pack, size_t index,
		std::string &err)
	{
		code_vcs_gitpack_entry &entry = pack.entries[index];
		const std::vector<unsigned char> &bytes = pack.bytes;
		size_t pos = (size_t)entry.offset;
		size_t end = (size_t)entry.data_end;
		unsigned char c;
		unsigned long long size;
		unsigned int shift;
		int type;

		if (pos >= end) return code_vcs_gitpack_fail(err, "truncated object header");
		c = bytes[pos++];
		type = (int)((c >> 4) & 7);
		size = (unsigned long long)(c & 0x0f);
		shift = 4;
		while ((c & 0x80) != 0)
		{
			if (pos >= end) return code_vcs_gitpack_fail(err, "truncated object size");
			c = bytes[pos++];
			if (shift >= 64) return code_vcs_gitpack_fail(err, "object size overflow");
			size |= ((unsigned long long)(c & 0x7f)) << shift;
			shift += 7;
		}
		if (type == 0 || type == 5 || type > 7)
		{
			return code_vcs_gitpack_fail(err, "invalid git object type: " +
				code_vcs_gitpack_num((unsigned long long)type));
		}
		entry.type = type;
		entry.size = size;
		entry.base_offset = 0;
		entry.base_sha1.clear();
		if (type == (int)CODE_VCS_GITPACK_TYPE_OFS_DELTA)
		{
			unsigned long long distance = 0;

			if (pos >= end) return code_vcs_gitpack_fail(err, "truncated OFS_DELTA base");
			c = bytes[pos++];
			distance = (unsigned long long)(c & 0x7f);
			while ((c & 0x80) != 0)
			{
				if (pos >= end)
				{
					return code_vcs_gitpack_fail(err, "truncated OFS_DELTA base");
				}
				c = bytes[pos++];
				if (distance >= (18446744073709551615ULL >> 7))
				{
					return code_vcs_gitpack_fail(err, "OFS_DELTA base offset overflow");
				}
				distance = ((distance + 1) << 7) | (unsigned long long)(c & 0x7f);
			}
			if (distance == 0 || distance > entry.offset)
			{
				return code_vcs_gitpack_fail(err, "invalid OFS_DELTA base offset");
			}
			entry.base_offset = entry.offset - distance;
		}
		else if (type == (int)CODE_VCS_GITPACK_TYPE_REF_DELTA)
		{
			if (end - pos < CODE_VCS_GITPACK_SHA1_SIZE)
			{
				return code_vcs_gitpack_fail(err, "truncated REF_DELTA base");
			}
			entry.base_sha1 = code_vcs_gitpack_hex_text(&bytes[pos],
				CODE_VCS_GITPACK_SHA1_SIZE);
			pos += CODE_VCS_GITPACK_SHA1_SIZE;
		}
		if (size > (unsigned long long)CODE_VCS_GITPACK_MAX_OBJECT)
		{
			return code_vcs_gitpack_fail(err, "git object too large: " +
				code_vcs_gitpack_num(size) + " bytes");
		}
		entry.data_offset = (unsigned long long)pos;
		if (entry.data_offset > entry.data_end)
		{
			return code_vcs_gitpack_fail(err, "truncated git object data");
		}
		return 0;
	}

	//offset ascending order of the entries of one pack (idx order is object name order)
	static bool code_vcs_gitpack_entry_less(const code_vcs_gitpack_entry &a,
		const code_vcs_gitpack_entry &b)
	{
		return a.offset < b.offset;
	}

	//load one .pack file: header, object count, SHA-1 checksums, entry offsets (contiguous
	//from byte 12 to pack size - 20), per entry header and CRC32
	static int code_vcs_gitpack_load_pack(Ccode_vcs_odb &odb,
		const std::vector<code_vcs_gitpack_index_entry> &index_entries,
		const std::string &index_pack_sha1, code_vcs_gitpack_pack &pack, std::string &err)
	{
		unsigned char digest[CODE_VCS_GITPACK_SHA1_SIZE];
		size_t total;
		size_t data_end;
		size_t i;
		unsigned int version;
		unsigned int count;
		int ret;

		err.clear();
		ret = odb.read_file(pack.pack_path, pack.bytes, CODE_VCS_GITPACK_MAX_PACK);
		if (ret == 1)
		{
			return code_vcs_gitpack_fail(err, "git pack too large: " + pack.pack_path);
		}
		if (ret != 0)
		{
			return code_vcs_gitpack_fail(err, "can not read git pack: " + pack.pack_path);
		}
		total = pack.bytes.size();
		if (total < (size_t)CODE_VCS_GITPACK_PACK_HEADER + CODE_VCS_GITPACK_PACK_TRAILER)
		{
			return code_vcs_gitpack_fail(err, "git pack is too small: " + pack.pack_path);
		}
		if (memcmp(&pack.bytes[0], CODE_VCS_GITPACK_PACK_MAGIC, 4) != 0)
		{
			return code_vcs_gitpack_fail(err, "invalid git pack magic: " + pack.pack_path);
		}
		version = code_vcs_gitpack_get_be32(&pack.bytes[4]);
		if (version != CODE_VCS_GITPACK_PACK_VERSION &&
			version != CODE_VCS_GITPACK_PACK_VERSION_3)
		{
			return code_vcs_gitpack_fail(err, "unsupported git pack version: " +
				code_vcs_gitpack_num((unsigned long long)version));
		}
		count = code_vcs_gitpack_get_be32(&pack.bytes[8]);
		if ((size_t)count != index_entries.size())
		{
			return code_vcs_gitpack_fail(err, "git pack object count " +
				code_vcs_gitpack_num((unsigned long long)count) +
				" does not match the index count " +
				code_vcs_gitpack_num((unsigned long long)index_entries.size()));
		}
		data_end = total - CODE_VCS_GITPACK_PACK_TRAILER;
		code_vcs_gitpack_sha1(&pack.bytes[0], data_end, digest);
		if (memcmp(digest, &pack.bytes[data_end], CODE_VCS_GITPACK_PACK_TRAILER) != 0)
		{
			return code_vcs_gitpack_fail(err, "git pack checksum mismatch: " + pack.pack_path);
		}
		if (code_vcs_gitpack_hex_text(digest, CODE_VCS_GITPACK_SHA1_SIZE) != index_pack_sha1)
		{
			return code_vcs_gitpack_fail(err, "git pack index does not name the pack: " +
				pack.pack_path);
		}
		pack.entries.clear();
		pack.entries.resize((size_t)count);
		for (i = 0; i < (size_t)count; ++i)
		{
			code_vcs_gitpack_entry &entry = pack.entries[i];

			entry.sha1 = index_entries[i].sha1;
			entry.crc = index_entries[i].crc;
			entry.offset = index_entries[i].offset;
			entry.data_offset = 0;
			entry.data_end = 0;
			entry.size = 0;
			entry.type = 0;
			entry.base_offset = 0;
			entry.base_sha1.clear();
			entry.state = 0;
			entry.object_type = 0;
			entry.payload.clear();
		}
		std::sort(pack.entries.begin(), pack.entries.end(),
			code_vcs_gitpack_entry_less);
		for (i = 0; i < pack.entries.size(); ++i)
		{
			unsigned long long next;

			if (pack.entries[i].offset < (unsigned long long)CODE_VCS_GITPACK_PACK_HEADER ||
				pack.entries[i].offset >= (unsigned long long)data_end)
			{
				return code_vcs_gitpack_fail(err, "git pack object offset out of range");
			}
			if (i == 0)
			{
				if (pack.entries[i].offset !=
					(unsigned long long)CODE_VCS_GITPACK_PACK_HEADER)
				{
					return code_vcs_gitpack_fail(err,
						"git pack object area does not start after the header");
				}
			}
			else if (pack.entries[i].offset <= pack.entries[i - 1].offset)
			{
				return code_vcs_gitpack_fail(err, "git pack object offsets are not strict");
			}
			next = (i + 1 < pack.entries.size()) ? pack.entries[i + 1].offset :
				(unsigned long long)data_end;
			pack.entries[i].data_end = next;
			if (code_vcs_gitpack_decode_entry(pack, i, err) != 0) return 1;
		}
		for (i = 0; i < pack.entries.size(); ++i)
		{
			unsigned int crc = code_vcs_gitpack_crc32(
				&pack.bytes[(size_t)pack.entries[i].offset],
				(size_t)(pack.entries[i].data_end - pack.entries[i].offset));

			if (crc != pack.entries[i].crc)
			{
				return code_vcs_gitpack_fail(err, "git pack object CRC32 mismatch: " +
					pack.entries[i].sha1);
			}
		}
		return 0;
	}

	//------------------------------------------------------------------------------
	//delta reconstruction (OFS_DELTA base offset / REF_DELTA base object name)
	//------------------------------------------------------------------------------

	static int code_vcs_gitpack_delta_varint(const std::vector<unsigned char> &delta,
		size_t &pos, unsigned long long &value, std::string &err)
	{
		unsigned long long result = 0;
		unsigned int shift = 0;
		unsigned char c;

		for (;;)
		{
			if (pos >= delta.size()) return code_vcs_gitpack_fail(err, "truncated delta header");
			c = delta[pos++];
			if (shift >= 64) return code_vcs_gitpack_fail(err, "delta size overflow");
			result |= ((unsigned long long)(c & 0x7f)) << shift;
			shift += 7;
			if ((c & 0x80) == 0) break;
		}
		value = result;
		return 0;
	}

	//apply one git delta: two varint sizes, then copy (base ranges) / insert (literal) ops
	static int code_vcs_gitpack_apply_delta(const std::vector<unsigned char> &base,
		const std::vector<unsigned char> &delta, std::vector<unsigned char> &out,
		std::string &err)
	{
		size_t pos = 0;
		unsigned long long base_size = 0;
		unsigned long long result_size = 0;

		err.clear();
		out.clear();
		if (code_vcs_gitpack_delta_varint(delta, pos, base_size, err) != 0) return 1;
		if (code_vcs_gitpack_delta_varint(delta, pos, result_size, err) != 0) return 1;
		if (base_size != (unsigned long long)base.size())
		{
			return code_vcs_gitpack_fail(err, "delta base size mismatch");
		}
		if (result_size > (unsigned long long)CODE_VCS_GITPACK_MAX_OBJECT)
		{
			return code_vcs_gitpack_fail(err, "delta result too large: " +
				code_vcs_gitpack_num(result_size) + " bytes");
		}
		out.reserve((size_t)result_size);
		while (pos < delta.size())
		{
			unsigned char op = delta[pos++];
			unsigned long long copy_offset = 0;
			unsigned long long copy_size = 0;
			size_t n;

			if ((op & 0x80) != 0)
			{
				for (n = 0; n < 4; ++n)
				{
					if ((op & (1u << n)) == 0) continue;
					if (pos >= delta.size())
					{
						return code_vcs_gitpack_fail(err, "truncated delta copy offset");
					}
					copy_offset |= ((unsigned long long)delta[pos++]) << (8 * n);
				}
				for (n = 0; n < 3; ++n)
				{
					if ((op & (0x10u << n)) == 0) continue;
					if (pos >= delta.size())
					{
						return code_vcs_gitpack_fail(err, "truncated delta copy size");
					}
					copy_size |= ((unsigned long long)delta[pos++]) << (8 * n);
				}
				if (copy_size == 0) copy_size = 0x10000ull;
				if (copy_offset > (unsigned long long)base.size() ||
					copy_size > (unsigned long long)base.size() - copy_offset)
				{
					return code_vcs_gitpack_fail(err, "delta copy out of range");
				}
				if (out.size() + (size_t)copy_size > (size_t)result_size)
				{
					return code_vcs_gitpack_fail(err, "delta result overrun");
				}
				out.insert(out.end(), base.begin() + (size_t)copy_offset,
					base.begin() + (size_t)(copy_offset + copy_size));
			}
			else if (op != 0)
			{
				if ((size_t)op > delta.size() - pos)
				{
					return code_vcs_gitpack_fail(err, "truncated delta insert data");
				}
				if (out.size() + (size_t)op > (size_t)result_size)
				{
					return code_vcs_gitpack_fail(err, "delta result overrun");
				}
				out.insert(out.end(), delta.begin() + pos, delta.begin() + pos + op);
				pos += op;
			}
			else
			{
				return code_vcs_gitpack_fail(err, "invalid delta instruction 0");
			}
		}
		if ((unsigned long long)out.size() != result_size)
		{
			return code_vcs_gitpack_fail(err, "delta result size mismatch");
		}
		return 0;
	}

	//find the pack entry whose offset is exactly `offset` (pack entries are offset ascending)
	static int code_vcs_gitpack_find_entry(const code_vcs_gitpack_pack &pack,
		unsigned long long offset, size_t &index)
	{
		size_t lo = 0;
		size_t hi = pack.entries.size();

		while (lo < hi)
		{
			size_t mid = lo + (hi - lo) / 2;

			if (pack.entries[mid].offset == offset)
			{
				index = mid;
				return 0;
			}
			if (pack.entries[mid].offset < offset) lo = mid + 1;
			else hi = mid;
		}
		return 1;
	}

	//resolve one entry to its final git type and payload (recursive for delta chains)
	static int code_vcs_gitpack_resolve(code_vcs_gitpack_context &ctx, size_t pack_index,
		size_t entry_index, int depth, std::string &err)
	{
		code_vcs_gitpack_pack &pack = ctx.packs[pack_index];
		code_vcs_gitpack_entry &entry = pack.entries[entry_index];
		std::string frame;
		std::string inflated;
		std::vector<unsigned char> payload;

		if (entry.state == 2) return 0;
		if (entry.state == 1)
		{
			return code_vcs_gitpack_fail(err, "delta cycle at object " + entry.sha1);
		}
		if (depth > CODE_VCS_GITPACK_MAX_DELTA_DEPTH)
		{
			return code_vcs_gitpack_fail(err, "delta chain too deep at object " + entry.sha1);
		}
		entry.state = 1;
		frame.assign((const char *)&pack.bytes[(size_t)entry.data_offset],
			(size_t)(entry.data_end - entry.data_offset));
		if (ctx.inflater->inflate_zlib(frame, inflated, err) != 0)
		{
			err = "corrupt zlib stream at object " + entry.sha1 + ": " + err;
			return 1;
		}
		payload.assign(inflated.begin(), inflated.end());
		if ((unsigned long long)payload.size() != entry.size)
		{
			err = "object size mismatch at " + entry.sha1 + ": header " +
				code_vcs_gitpack_num(entry.size) + " bytes, inflated " +
				code_vcs_gitpack_num((unsigned long long)payload.size()) + " bytes";
			return 1;
		}
		if (entry.type == (int)CODE_VCS_GITPACK_TYPE_OFS_DELTA)
		{
			std::vector<unsigned char> result;
			size_t base_index = 0;

			if (code_vcs_gitpack_find_entry(pack, entry.base_offset, base_index) != 0 ||
				base_index >= entry_index)
			{
				err = "OFS_DELTA base offset not found at object " + entry.sha1;
				return 1;
			}
			if (code_vcs_gitpack_resolve(ctx, pack_index, base_index, depth + 1, err) != 0)
			{
				return 1;
			}
			if (code_vcs_gitpack_apply_delta(pack.entries[base_index].payload, payload,
				result, err) != 0)
			{
				err = "corrupt OFS_DELTA at object " + entry.sha1 + ": " + err;
				return 1;
			}
			entry.object_type = pack.entries[base_index].object_type;
			payload.swap(result);
		}
		else if (entry.type == (int)CODE_VCS_GITPACK_TYPE_REF_DELTA)
		{
			std::map<std::string, code_vcs_gitpack_object_ref>::const_iterator it =
				ctx.objects.find(entry.base_sha1);
			std::vector<unsigned char> result;
			size_t base_pack;
			size_t base_entry;

			if (it == ctx.objects.end())
			{
				err = "REF_DELTA base object not found: " + entry.base_sha1;
				return 1;
			}
			base_pack = it->second.pack;
			base_entry = it->second.entry;
			if (code_vcs_gitpack_resolve(ctx, base_pack, base_entry, depth + 1, err) != 0)
			{
				return 1;
			}
			if (code_vcs_gitpack_apply_delta(
				ctx.packs[base_pack].entries[base_entry].payload, payload, result, err) != 0)
			{
				err = "corrupt REF_DELTA at object " + entry.sha1 + ": " + err;
				return 1;
			}
			entry.object_type = ctx.packs[base_pack].entries[base_entry].object_type;
			payload.swap(result);
		}
		else
		{
			entry.object_type = entry.type;//a plain object carries its own type
		}
		if (payload.size() > CODE_VCS_GITPACK_MAX_OBJECT)
		{
			err = "object too large after delta: " + entry.sha1 + " (" +
				code_vcs_gitpack_num((unsigned long long)payload.size()) + " bytes)";
			return 1;
		}
		ctx.total_payload_bytes += (unsigned long long)payload.size();
		if (ctx.total_payload_bytes > (unsigned long long)CODE_VCS_GITPACK_MAX_TOTAL)
		{
			err = "decoded git object data too large (max 1 GiB)";
			return 1;
		}
		entry.payload.swap(payload);
		entry.state = 2;
		return 0;
	}

	//------------------------------------------------------------------------------
	//P146: gitlink (submodule) object names. A tree entry with mode "160000" is a gitlink:
	//its object name is a commit of another repository, so the target object is normally
	//absent from the superproject pack and from the .code object store. .code keeps the 20
	//byte git object name in a 32 byte slot by left aligning it and zero filling the
	//remaining 12 bytes (64 hex = 40 hex + 24 '0'); the placeholder is not a content
	//address - it is only ever attached to a 160000 entry, and export-git recovers the
	//original 20 byte name from it.
	//------------------------------------------------------------------------------

	static bool code_vcs_gitpack_gitlink_placeholder(const std::string &sha1,
		std::string &sha256)
	{
		sha256.clear();
		if (!code_vcs_gitpack_hex_ok(sha1, CODE_VCS_GITPACK_SHA1_HEX)) return false;
		sha256 = code_vcs_lower(sha1);
		sha256.append(CODE_VCS_GITPACK_SHA256_HEX - CODE_VCS_GITPACK_SHA1_HEX, '0');
		return true;
	}

	//reverse of the gitlink placeholder: the first 40 hex chars are the git object name and
	//the 24 tail hex chars must be zero (a non zero tail means a corrupted .code entry)
	static bool code_vcs_gitpack_gitlink_sha1(const std::string &sha256, std::string &sha1)
	{
		size_t i;

		sha1.clear();
		if (sha256.size() != CODE_VCS_GITPACK_SHA256_HEX) return false;
		for (i = CODE_VCS_GITPACK_SHA1_HEX; i < sha256.size(); ++i)
		{
			if (sha256[i] != '0') return false;
		}
		sha1 = code_vcs_lower(sha256.substr(0, CODE_VCS_GITPACK_SHA1_HEX));
		return code_vcs_gitpack_hex_ok(sha1, CODE_VCS_GITPACK_SHA1_HEX);
	}

	//------------------------------------------------------------------------------
	//pre-write validation: every object dependency must be inside the imported packs and
	//every tree/commit/tag payload must be structurally sound before the first write
	//------------------------------------------------------------------------------

	static int code_vcs_gitpack_validate_object(code_vcs_gitpack_context &ctx,
		const std::string &sha1, std::string &err)
	{
		std::map<std::string, code_vcs_gitpack_object_ref>::const_iterator it =
			ctx.objects.find(sha1);
		const code_vcs_gitpack_entry *entry;
		std::vector<code_vcs_gitpack_tree_item> items;
		std::vector<code_vcs_gitpack_oid_span> spans;
		std::vector<std::string> parents;
		std::string target;
		std::string type;
		std::string tree;
		size_t i;

		if (it == ctx.objects.end())
		{
			return code_vcs_gitpack_fail(err, "object not found: " + sha1);
		}
		entry = &ctx.packs[it->second.pack].entries[it->second.entry];
		if (entry->object_type == (int)CODE_VCS_GITPACK_TYPE_TREE)
		{
			if (code_vcs_gitpack_parse_tree(entry->payload, items, err) != 0)
			{
				err = "corrupt tree object " + sha1 + ": " + err;
				return 1;
			}
			for (i = 0; i < items.size(); ++i)
			{
				//P146: a gitlink points at a commit of another repository, so its object is
				//not expected inside this pack; only its object name text is kept
				if (items[i].mode == "160000") continue;
				if (ctx.objects.find(items[i].sha1) == ctx.objects.end())
				{
					err = "tree " + sha1 + " references missing object " + items[i].sha1;
					return 1;
				}
			}
			return 0;
		}
		if (entry->object_type == (int)CODE_VCS_GITPACK_TYPE_COMMIT)
		{
			std::map<std::string, code_vcs_gitpack_object_ref>::const_iterator tree_it;

			if (code_vcs_gitpack_parse_commit(entry->payload, tree, parents, spans,
				err) != 0)
			{
				err = "corrupt commit object " + sha1 + ": " + err;
				return 1;
			}
			tree_it = ctx.objects.find(tree);
			if (tree_it == ctx.objects.end())
			{
				return code_vcs_gitpack_fail(err,
					"commit " + sha1 + " references missing tree " + tree);
			}
			if (ctx.packs[tree_it->second.pack].entries[tree_it->second.entry].object_type !=
				(int)CODE_VCS_GITPACK_TYPE_TREE)
			{
				return code_vcs_gitpack_fail(err,
					"commit " + sha1 + " tree is not a tree object: " + tree);
			}
			for (i = 0; i < parents.size(); ++i)
			{
				std::map<std::string, code_vcs_gitpack_object_ref>::const_iterator p_it =
					ctx.objects.find(parents[i]);

				if (p_it == ctx.objects.end())
				{
					return code_vcs_gitpack_fail(err, "commit " + sha1 +
						" references missing parent " + parents[i]);
				}
				if (ctx.packs[p_it->second.pack].entries[p_it->second.entry].object_type !=
					(int)CODE_VCS_GITPACK_TYPE_COMMIT)
				{
					return code_vcs_gitpack_fail(err, "commit " + sha1 +
						" parent is not a commit object: " + parents[i]);
				}
			}
			return 0;
		}
		if (entry->object_type == (int)CODE_VCS_GITPACK_TYPE_TAG)
		{
			std::map<std::string, code_vcs_gitpack_object_ref>::const_iterator t_it;
			const char *target_type;

			if (code_vcs_gitpack_parse_tag(entry->payload, target, type, spans, err) != 0)
			{
				err = "corrupt tag object " + sha1 + ": " + err;
				return 1;
			}
			t_it = ctx.objects.find(target);
			if (t_it == ctx.objects.end())
			{
				return code_vcs_gitpack_fail(err,
					"tag " + sha1 + " references missing object " + target);
			}
			target_type = code_vcs_gitpack_type_name(
				ctx.packs[t_it->second.pack].entries[t_it->second.entry].object_type);
			if (!target_type || type != target_type)
			{
				return code_vcs_gitpack_fail(err, "tag " + sha1 +
					" type '" + type + "' does not match its target object " + target);
			}
			return 0;
		}
		return 0;
	}

	//------------------------------------------------------------------------------
	//git refs: packed-refs + loose refs/heads, refs/tags + .git/HEAD
	//------------------------------------------------------------------------------

	static int code_vcs_gitpack_add_ref(code_vcs_gitpack_refs &refs,
		const std::string &ref_name, const std::string &sha1, std::string &err)
	{
		static const char *heads = "refs/heads/";
		static const char *tags = "refs/tags/";

		if (!code_vcs_is_valid_ref_name(ref_name))
		{
			return code_vcs_gitpack_fail(err, "invalid git ref name: " + ref_name);
		}
		if (ref_name.compare(0, strlen(heads), heads) == 0)
		{
			refs.heads[ref_name.substr(strlen(heads))] = sha1;
			return 0;
		}
		if (ref_name.compare(0, strlen(tags), tags) == 0)
		{
			refs.tags[ref_name.substr(strlen(tags))] = sha1;
			return 0;
		}
		return 0;//other git ref namespaces (remotes/notes/...) are not imported
	}

	static int code_vcs_gitpack_walk_refs(const std::string &dir,
		const std::string &prefix, code_vcs_gitpack_refs &refs, int depth,
		std::string &err)
	{
		std::vector<std::string> names;
		std::vector<int> is_dir;
		size_t i;

		if (depth > CODE_VCS_MAX_DEPTH)
		{
			return code_vcs_gitpack_fail(err, "git ref directory too deep: " + dir);
		}
		if (!code_vcs_dir_exists(dir)) return 0;
		if (code_vcs_list_dir(dir, names, is_dir) != 0)
		{
			return code_vcs_gitpack_fail(err, "can not open git ref directory: " + dir);
		}
		for (i = 0; i < names.size(); ++i)
		{
			std::string full = code_vcs_join(dir, names[i]);
			std::string ref_name = prefix + "/" + names[i];

			if (names[i].size() >= 5 &&
				code_vcs_lower(names[i].substr(names[i].size() - 5)) == ".lock")
			{
				continue;
			}
			if (is_dir[i])
			{
				if (code_vcs_gitpack_walk_refs(full, ref_name, refs, depth + 1, err) != 0)
				{
					return 1;
				}
				continue;
			}
			{
				std::string text;
				int status = code_vcs_gitpack_read_text_file(full, text, CODE_VCS_MAX_REF);

				if (status == 1)
				{
					return code_vcs_gitpack_fail(err, "git ref file too large: " + full);
				}
				if (status != 0)
				{
					return code_vcs_gitpack_fail(err, "can not read git ref: " + full);
				}
				code_vcs_trim(text);
				if (!code_vcs_gitpack_hex_ok(text,
					(size_t)CODE_VCS_GITPACK_SHA1_SIZE * 2))
				{
					return code_vcs_gitpack_fail(err, "invalid git ref value: " + full);
				}
				if (code_vcs_gitpack_add_ref(refs, ref_name, code_vcs_lower(text),
					err) != 0)
				{
					return 1;
				}
			}
		}
		return 0;
	}

	static int code_vcs_gitpack_read_packed_refs(const std::string &git_dir,
		code_vcs_gitpack_refs &refs, std::string &err)
	{
		std::string path = code_vcs_join(git_dir, "packed-refs");
		std::string text;
		size_t pos = 0;
		int status;

		if (!code_vcs_file_exists(path)) return 0;
		status = code_vcs_gitpack_read_text_file(path, text, CODE_VCS_MAX_FILE);
		if (status == 1)
		{
			return code_vcs_gitpack_fail(err, "git packed-refs too large: " + path);
		}
		if (status != 0)
		{
			return code_vcs_gitpack_fail(err, "can not read git packed-refs: " + path);
		}
		while (pos < text.size())
		{
			size_t end = text.find('\n', pos);
			std::string line;

			if (end == std::string::npos)
			{
				line = text.substr(pos);
				pos = text.size();
			}
			else
			{
				line = text.substr(pos, end - pos);
				pos = end + 1;
			}
			if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
			if (line.empty() || line[0] == '#') continue;
			if (line[0] == '^') continue;//peeled target of the previous annotated tag
			{
				size_t space = line.find(' ');
				std::string sha1;
				std::string ref_name;

				if (space != (size_t)CODE_VCS_GITPACK_SHA1_SIZE * 2)
				{
					return code_vcs_gitpack_fail(err,
						"invalid git packed-refs line: " + path);
				}
				sha1 = line.substr(0, space);
				ref_name = line.substr(space + 1);
				code_vcs_trim(ref_name);
				if (!code_vcs_gitpack_hex_ok(sha1,
					(size_t)CODE_VCS_GITPACK_SHA1_SIZE * 2))
				{
					return code_vcs_gitpack_fail(err,
						"invalid git packed-refs object name: " + path);
				}
				if (code_vcs_gitpack_add_ref(refs, ref_name, code_vcs_lower(sha1),
					err) != 0)
				{
					return 1;
				}
			}
		}
		return 0;
	}

	static void code_vcs_gitpack_read_head_file(const std::string &git_dir,
		code_vcs_gitpack_refs &refs)
	{
		std::string path = code_vcs_join(git_dir, "HEAD");
		std::string text;
		static const char *ref_prefix = "ref: ";
		static const char *head_prefix = "refs/heads/";

		if (code_vcs_gitpack_read_text_file(path, text, CODE_VCS_MAX_REF) != 0) return;
		code_vcs_trim(text);
		if (text.compare(0, strlen(ref_prefix), ref_prefix) == 0)
		{
			std::string ref = text.substr(strlen(ref_prefix));

			code_vcs_trim(ref);
			if (ref.compare(0, strlen(head_prefix), head_prefix) == 0)
			{
				refs.head_ref = ref.substr(strlen(head_prefix));
			}
			return;
		}
		if (code_vcs_gitpack_hex_ok(text, (size_t)CODE_VCS_GITPACK_SHA1_SIZE * 2))
		{
			refs.head_sha1 = code_vcs_lower(text);
		}
	}

	//read every imported git ref: packed-refs first, loose refs override (git precedence),
	//.git/HEAD records the default branch (symbolic) or the detached commit
	static int code_vcs_gitpack_collect_refs(const std::string &git_dir,
		code_vcs_gitpack_refs &refs, std::string &err)
	{
		refs.heads.clear();
		refs.tags.clear();
		refs.head_ref.clear();
		refs.head_sha1.clear();
		err.clear();
		code_vcs_gitpack_read_head_file(git_dir, refs);
		if (code_vcs_gitpack_read_packed_refs(git_dir, refs, err) != 0) return 1;
		if (code_vcs_gitpack_walk_refs(
			code_vcs_join(git_dir, code_vcs_join("refs", "heads")), "refs/heads", refs,
			0, err) != 0)
		{
			return 1;
		}
		if (code_vcs_gitpack_walk_refs(
			code_vcs_join(git_dir, code_vcs_join("refs", "tags")), "refs/tags", refs,
			0, err) != 0)
		{
			return 1;
		}
		return 0;
	}

	//------------------------------------------------------------------------------
	//.code/import.map persistence (one "<sha1 40 hex> <sha256 64 hex>" line per object)
	//------------------------------------------------------------------------------

	static int code_vcs_gitpack_load_map(Ccode_vcs_odb &odb, const std::string &path,
		std::map<std::string, std::string> &map, std::string &err)
	{
		std::vector<unsigned char> data;
		std::string text;
		size_t pos = 0;
		int ret;

		map.clear();
		err.clear();
		if (!code_vcs_file_exists(path)) return 0;
		ret = odb.read_file(path, data, CODE_VCS_MAX_FILE);
		if (ret == 1) return code_vcs_gitpack_fail(err, "import map too large: " + path);
		if (ret != 0) return code_vcs_gitpack_fail(err, "can not read import map: " + path);
		if (!data.empty()) text.assign((const char *)&data[0], data.size());
		while (pos < text.size())
		{
			size_t end = text.find('\n', pos);
			std::string line;
			std::string sha1;

			if (end == std::string::npos)
			{
				line = text.substr(pos);
				pos = text.size();
			}
			else
			{
				line = text.substr(pos, end - pos);
				pos = end + 1;
			}
			if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
			if (line.empty()) continue;
			if (line.size() != (size_t)CODE_VCS_GITPACK_SHA1_SIZE * 2 + 1 +
				(size_t)CODE_VCS_GITPACK_SHA256_SIZE * 2 || line[40] != ' ' ||
				!code_vcs_gitpack_hex_ok(line.substr(0, 40), 40) ||
				!code_vcs_gitpack_hex_ok(line.substr(41), 64))
			{
				return code_vcs_gitpack_fail(err, "invalid import map line in: " + path);
			}
			sha1 = code_vcs_lower(line.substr(0, 40));
			if (map.find(sha1) != map.end())
			{
				return code_vcs_gitpack_fail(err, "duplicate import map entry: " + sha1);
			}
			map[sha1] = code_vcs_lower(line.substr(41));
		}
		return 0;
	}

	static int code_vcs_gitpack_write_map(const std::string &path,
		const std::map<std::string, std::string> &map, std::string &err)
	{
		std::string text;
		std::map<std::string, std::string>::const_iterator it;

		err.clear();
		text.reserve(map.size() * 106 + 1);
		for (it = map.begin(); it != map.end(); ++it)
		{
			text += it->first;
			text += ' ';
			text += it->second;
			text += '\n';
		}
		if (code_vcs_write_file_locked(path, text) != 0)
		{
			return code_vcs_gitpack_fail(err, "can not write import map: " + path);
		}
		return 0;
	}

	//a mapped object whose loose file already exists is trusted and skipped: the mapping is
	//deterministic, so a repeated import neither re-hashes nor rewrites the whole history
	static void code_vcs_gitpack_preload_translations(Ccode_vcs_odb &odb,
		const std::map<std::string, std::string> &map,
		const std::map<std::string, code_vcs_gitpack_object_ref> &objects,
		std::map<std::string, code_vcs_gitpack_translation> &translations)
	{
		std::map<std::string, code_vcs_gitpack_object_ref>::const_iterator it;

		translations.clear();
		for (it = objects.begin(); it != objects.end(); ++it)
		{
			std::map<std::string, std::string>::const_iterator mapped = map.find(it->first);
			code_vcs_gitpack_translation translation;

			if (mapped == map.end()) continue;
			if (!code_vcs_file_exists(odb.object_path(mapped->second))) continue;
			translation.sha256 = mapped->second;
			translation.state = 2;
			translations[it->first] = translation;
		}
	}

	//------------------------------------------------------------------------------
	//translation: recursively rebuild one git object as the SHA-256 .code object, walking
	//blob -> tree -> commit/tag so a dependency is always mapped before it is embedded
	//------------------------------------------------------------------------------

	static int code_vcs_gitpack_translate_object(code_vcs_gitpack_context &ctx,
		Ccode_vcs_odb &odb, const std::string &sha1,
		std::map<std::string, code_vcs_gitpack_translation> &translations,
		std::string &err)
	{
		std::map<std::string, code_vcs_gitpack_translation>::iterator state_it;
		std::map<std::string, code_vcs_gitpack_object_ref>::const_iterator object_it;
		const code_vcs_gitpack_entry *entry;
		std::vector<unsigned char> translated;
		std::vector<unsigned char> envelope;
		std::vector<unsigned char> raw;
		std::vector<code_vcs_gitpack_tree_item> items;
		std::vector<code_vcs_gitpack_oid_span> spans;
		std::vector<std::string> parents;
		std::vector<std::string> mapped;
		std::string tree;
		std::string target;
		std::string type;
		std::string sha256;
		size_t i;

		state_it = translations.find(sha1);
		if (state_it != translations.end())
		{
			if (state_it->second.state == 2) return 0;
			if (state_it->second.state == 1)
			{
				return code_vcs_gitpack_fail(err, "object dependency cycle at " + sha1);
			}
		}
		object_it = ctx.objects.find(sha1);
		if (object_it == ctx.objects.end())
		{
			return code_vcs_gitpack_fail(err, "object not found: " + sha1);
		}
		entry = &ctx.packs[object_it->second.pack].entries[object_it->second.entry];
		{
			code_vcs_gitpack_translation pending;

			pending.state = 1;
			translations[sha1] = pending;
		}
		if (entry->object_type == (int)CODE_VCS_GITPACK_TYPE_TREE)
		{
			if (code_vcs_gitpack_parse_tree(entry->payload, items, err) != 0)
			{
				err = "corrupt tree object " + sha1 + ": " + err;
				return 1;
			}
			translated.reserve(entry->payload.size() + items.size() * 12);
			for (i = 0; i < items.size(); ++i)
			{
				if (items[i].mode == "160000")
				{
					//P146: gitlink: the target commit is not part of this history, so map the
					//20 byte git object name into the 32 byte placeholder instead of walking
					//an object that is not in the pack
					std::string placeholder;

					raw.clear();
					if (!code_vcs_gitpack_gitlink_placeholder(items[i].sha1,
						placeholder) || !code_vcs_hex_to_bytes(placeholder, raw) ||
						raw.size() != (size_t)CODE_VCS_GITPACK_SHA256_SIZE)
					{
						return code_vcs_gitpack_fail(err, "invalid gitlink object name " +
							items[i].sha1 + " in tree " + sha1);
					}
					translated.insert(translated.end(), items[i].mode.begin(),
						items[i].mode.end());
					translated.push_back(' ');
					translated.insert(translated.end(), items[i].name.begin(),
						items[i].name.end());
					translated.push_back(0);
					translated.insert(translated.end(), raw.begin(), raw.end());
					continue;
				}
				if (code_vcs_gitpack_translate_object(ctx, odb, items[i].sha1,
					translations, err) != 0)
				{
					return 1;
				}
				raw.clear();
				if (!code_vcs_hex_to_bytes(translations[items[i].sha1].sha256, raw) ||
					raw.size() != (size_t)CODE_VCS_GITPACK_SHA256_SIZE)
				{
					return code_vcs_gitpack_fail(err,
						"invalid mapped object name for " + items[i].sha1);
				}
				translated.insert(translated.end(), items[i].mode.begin(),
					items[i].mode.end());
				translated.push_back(' ');
				translated.insert(translated.end(), items[i].name.begin(),
					items[i].name.end());
				translated.push_back(0);
				translated.insert(translated.end(), raw.begin(), raw.end());
			}
		}
		else if (entry->object_type == (int)CODE_VCS_GITPACK_TYPE_COMMIT)
		{
			if (code_vcs_gitpack_parse_commit(entry->payload, tree, parents, spans,
				err) != 0)
			{
				err = "corrupt commit object " + sha1 + ": " + err;
				return 1;
			}
			mapped.resize(spans.size());
			for (i = 0; i < spans.size(); ++i)
			{
				if (code_vcs_gitpack_translate_object(ctx, odb, spans[i].sha1,
					translations, err) != 0)
				{
					return 1;
				}
				mapped[i] = translations[spans[i].sha1].sha256;
			}
			if (code_vcs_gitpack_rewrite_oids(entry->payload, spans, mapped,
				translated, err) != 0)
			{
				return 1;
			}
		}
		else if (entry->object_type == (int)CODE_VCS_GITPACK_TYPE_TAG)
		{
			if (code_vcs_gitpack_parse_tag(entry->payload, target, type, spans, err) != 0)
			{
				err = "corrupt tag object " + sha1 + ": " + err;
				return 1;
			}
			mapped.resize(spans.size());
			for (i = 0; i < spans.size(); ++i)
			{
				if (code_vcs_gitpack_translate_object(ctx, odb, spans[i].sha1,
					translations, err) != 0)
				{
					return 1;
				}
				mapped[i] = translations[spans[i].sha1].sha256;
			}
			if (code_vcs_gitpack_rewrite_oids(entry->payload, spans, mapped,
				translated, err) != 0)
			{
				return 1;
			}
		}
		else
		{
			translated = entry->payload;//blob: the payload bytes stay identical
		}
		if (translated.size() > CODE_VCS_GITPACK_MAX_OBJECT)
		{
			return code_vcs_gitpack_fail(err, "translated object too large: " + sha1);
		}
		if (code_vcs_gitpack_build_envelope(entry->object_type, translated,
			envelope) != 0)
		{
			return code_vcs_gitpack_fail(err,
				"can not build the object envelope for " + sha1);
		}
		sha256 = code_vcs_gitpack_sha256_hex(envelope.empty() ? nullptr : &envelope[0],
			envelope.size());
		if (odb.store_object(sha256, envelope) != 0)
		{
			return code_vcs_gitpack_fail(err, "can not store the translated object " + sha1);
		}
		{
			code_vcs_gitpack_translation done;

			done.sha256 = sha256;
			done.state = 2;
			translations[sha1] = done;
		}
		return 0;
	}

	//------------------------------------------------------------------------------
	//.code/imported/HEAD and refs/imported writing (existing HEAD/refs/heads stay untouched)
	//------------------------------------------------------------------------------

	static int code_vcs_gitpack_write_ref(const std::string &repo_dir,
		const std::string &ref_name, const std::string &sha, int overwrite,
		std::string &err)
	{
		std::string path = code_vcs_native_path(repo_dir, ref_name);
		std::string parent = code_vcs_parent(path);
		std::string old_text;

		err.clear();
		if (!code_vcs_is_sha(sha))
		{
			return code_vcs_gitpack_fail(err, "invalid ref value: " + ref_name);
		}
		if (!code_vcs_is_valid_ref_name(ref_name))
		{
			return code_vcs_gitpack_fail(err, "invalid ref name: " + ref_name);
		}
		if (!parent.empty() && code_vcs_make_dirs(parent) != 0)
		{
			return code_vcs_gitpack_fail(err, "can not create ref directory: " + parent);
		}
		if (code_vcs_file_exists(path))
		{
			if (code_vcs_gitpack_read_text_file(path, old_text, CODE_VCS_MAX_REF) == 1)
			{
				return code_vcs_gitpack_fail(err, "existing ref is too large: " +
					ref_name);
			}
			code_vcs_trim(old_text);
			if (old_text == sha) return 0;
			if (!overwrite)
			{
				code_vcs_warn("existing ref kept: " + ref_name);
				return 0;
			}
		}
		if (code_vcs_write_file_locked(path, sha + "\n") != 0)
		{
			return code_vcs_gitpack_fail(err, "can not write ref: " + ref_name);
		}
		return 0;
	}

	static int code_vcs_gitpack_write_head_file(const std::string &repo_dir,
		const std::string &rel, const std::string &text, std::string &err)
	{
		std::string path = code_vcs_native_path(repo_dir, rel);
		std::string parent = code_vcs_parent(path);

		err.clear();
		if (!parent.empty() && code_vcs_make_dirs(parent) != 0)
		{
			return code_vcs_gitpack_fail(err, "can not create head directory: " +
				parent);
		}
		if (code_vcs_write_file_locked(path, text) != 0)
		{
			return code_vcs_gitpack_fail(err, "can not write " + rel);
		}
		return 0;
	}

	//------------------------------------------------------------------------------
	//P127 reverse export: .code SHA-256 object -> git SHA-1 object
	//
	//the mirror of the import: every object reachable from the .code refs/heads/* and
	//refs/tags/* is rebuilt as a git object. A blob payload stays byte identical, a .code
	//tree payload "<mode> <name>\0<32 byte oid>" is rewritten to "<mode> <name>\0<20 byte
	//oid>" (mode text kept verbatim, the directory mode stays "40000"), a commit "tree "/
	//"parent " 64 hex object name becomes 40 hex and an annotated tag "object" 64 hex object
	//name becomes 40 hex; every other byte (author/committer, extra headers, gpg signature,
	//tagger and message) is kept. Dependencies are translated bottom up, so a tree/commit/tag
	//never embeds an object name that is not translated yet, and the git object id is the
	//SHA-1 of "<type> <size>\0<payload>". The second phase writes the standard git repository
	//(<dir>/.git): every object as the zlib stream of its envelope under
	//objects/<sha1[0:2]>/<sha1[2:]>, refs/heads/*, refs/tags/*, HEAD and a minimal config.
	//------------------------------------------------------------------------------

	static int code_vcs_gitpack_export_fail(const std::string &detail)
	{
		code_vcs_error("export git: " + detail);
		return 1;
	}

	//true when `path` is `root` itself or lies below it (separator aware, host separators)
	static bool code_vcs_gitpack_export_path_under(const std::string &path,
		const std::string &root)
	{
		if (path.size() <= root.size()) return path == root;
		if (path.compare(0, root.size(), root) != 0) return false;
		return code_vcs_is_sep(path[root.size()]);
	}

	//Ccode_vcs_refs::list_refs keys are the full ref names ("refs/heads/<name>"); the export
	//keeps the short branch/tag name in the map so it can write .git/refs/<kind>/<name>
	static void code_vcs_gitpack_export_shorten_refs(std::map<std::string, std::string> &refs,
		const std::string &prefix)
	{
		std::map<std::string, std::string> shortened;
		std::map<std::string, std::string>::const_iterator it;

		for (it = refs.begin(); it != refs.end(); ++it)
		{
			if (it->first.size() <= prefix.size()) continue;
			if (it->first.compare(0, prefix.size(), prefix) != 0) continue;
			shortened[it->first.substr(prefix.size())] = it->second;
		}
		refs.swap(shortened);
	}

	//".code object type name" -> git object type value (1=commit, 2=tree, 3=blob, 4=tag)
	static int code_vcs_gitpack_native_type_value(const std::string &name, int &type)
	{
		if (name == "commit")
		{
			type = (int)CODE_VCS_GITPACK_TYPE_COMMIT;
			return 0;
		}
		if (name == "tree")
		{
			type = (int)CODE_VCS_GITPACK_TYPE_TREE;
			return 0;
		}
		if (name == "blob")
		{
			type = (int)CODE_VCS_GITPACK_TYPE_BLOB;
			return 0;
		}
		if (name == "tag")
		{
			type = (int)CODE_VCS_GITPACK_TYPE_TAG;
			return 0;
		}
		type = 0;
		return 1;
	}

	//expected git object type of a tree entry mode; -1 for a mode a standard git tree may not
	//carry (git fsck --strict rejects it, so the export fails before writing anything)
	static int code_vcs_gitpack_export_mode_type(const std::string &mode)
	{
		if (mode == "40000" || mode == "040000") return (int)CODE_VCS_GITPACK_TYPE_TREE;
		if (mode == "160000") return (int)CODE_VCS_GITPACK_TYPE_COMMIT;
		if (mode == "100644" || mode == "100755" || mode == "120000")
		{
			return (int)CODE_VCS_GITPACK_TYPE_BLOB;
		}
		return -1;
	}

	//parse a .code tree payload "<mode> <name>\0<32 byte sha256 oid>"...; the mode text and
	//name are kept verbatim, only the object name is replaced by the mapped 20 byte one
	static int code_vcs_gitpack_parse_native_tree(const std::vector<unsigned char> &payload,
		std::vector<code_vcs_gitpack_native_tree_item> &items, std::string &err)
	{
		size_t pos = 0;

		items.clear();
		err.clear();
		while (pos < payload.size())
		{
			size_t space = pos;
			size_t nul;
			size_t mode_len;
			size_t i;
			code_vcs_gitpack_native_tree_item item;

			while (space < payload.size() && payload[space] != ' ') ++space;
			if (space >= payload.size())
			{
				return code_vcs_gitpack_fail(err,
					"tree entry mode is not terminated by a space");
			}
			mode_len = space - pos;
			if (mode_len == 0 || mode_len > 6)
			{
				return code_vcs_gitpack_fail(err, "invalid tree entry mode length");
			}
			for (i = pos; i < space; ++i)
			{
				if (payload[i] < '0' || payload[i] > '7')
				{
					return code_vcs_gitpack_fail(err, "invalid tree entry mode text");
				}
			}
			nul = space + 1;
			while (nul < payload.size() && payload[nul] != 0) ++nul;
			if (nul >= payload.size())
			{
				return code_vcs_gitpack_fail(err, "tree entry name is not NUL-terminated");
			}
			if (nul == space + 1)
			{
				return code_vcs_gitpack_fail(err, "tree entry has an empty name");
			}
			if (payload.size() - nul - 1 < (size_t)CODE_VCS_GITPACK_SHA256_SIZE)
			{
				return code_vcs_gitpack_fail(err, "truncated tree entry object name");
			}
			item.mode.assign((const char *)&payload[pos], mode_len);
			item.name.assign((const char *)&payload[space + 1], nul - space - 1);
			if (item.name.find('/') != std::string::npos)
			{
				return code_vcs_gitpack_fail(err, "tree entry name contains '/'");
			}
			item.sha256 = code_vcs_gitpack_hex_text(&payload[nul + 1],
				CODE_VCS_GITPACK_SHA256_SIZE);
			items.push_back(item);
			pos = nul + 1 + CODE_VCS_GITPACK_SHA256_SIZE;
		}
		return 0;
	}

	//parse the .code commit header: one "tree <64 hex>" line, zero or more "parent <64 hex>"
	//lines; every other header byte (author/committer/encoding/gpgsig/mergetag continuation)
	//and the whole message are untouched, only the recorded 64 hex spans are rewritten
	static int code_vcs_gitpack_parse_native_commit(const std::vector<unsigned char> &payload,
		std::string &tree, std::vector<std::string> &parents,
		std::vector<code_vcs_gitpack_native_oid_span> &spans, std::string &err)
	{
		size_t pos = 0;

		tree.clear();
		parents.clear();
		spans.clear();
		err.clear();
		while (pos < payload.size())
		{
			size_t end = pos;
			size_t line_len;
			code_vcs_gitpack_native_oid_span span;

			while (end < payload.size() && payload[end] != '\n') ++end;
			line_len = end - pos;
			if (line_len == 0) break;//blank line: the message follows and is kept verbatim
			if (payload[pos] == ' ')
			{
				//continuation line of a multi line header (gpgsig): no object name here
				if (end >= payload.size()) break;
				pos = end + 1;
				continue;
			}
			if (line_len == 5 + CODE_VCS_GITPACK_SHA256_HEX &&
				memcmp(&payload[pos], "tree ", 5) == 0)
			{
				if (!tree.empty())
				{
					return code_vcs_gitpack_fail(err,
						"commit has more than one tree line");
				}
				if (!code_vcs_gitpack_hex_ok_raw(&payload[pos + 5],
					CODE_VCS_GITPACK_SHA256_HEX))
				{
					return code_vcs_gitpack_fail(err, "invalid commit tree object name");
				}
				tree = code_vcs_lower(std::string((const char *)&payload[pos + 5],
					CODE_VCS_GITPACK_SHA256_HEX));
				span.offset = pos + 5;
				span.sha256 = tree;
				spans.push_back(span);
			}
			else if (line_len == 7 + CODE_VCS_GITPACK_SHA256_HEX &&
				memcmp(&payload[pos], "parent ", 7) == 0)
			{
				if (!code_vcs_gitpack_hex_ok_raw(&payload[pos + 7],
					CODE_VCS_GITPACK_SHA256_HEX))
				{
					return code_vcs_gitpack_fail(err,
						"invalid commit parent object name");
				}
				span.offset = pos + 7;
				span.sha256 = code_vcs_lower(std::string((const char *)&payload[pos + 7],
					CODE_VCS_GITPACK_SHA256_HEX));
				parents.push_back(span.sha256);
				spans.push_back(span);
			}
			if (end >= payload.size()) break;
			pos = end + 1;
		}
		if (tree.empty()) return code_vcs_gitpack_fail(err, "commit has no tree line");
		return 0;
	}

	//parse an annotated tag header: "object <64 hex>" first, "type <name>" somewhere in the
	//header; every other tag byte and the signed message are kept verbatim
	static int code_vcs_gitpack_parse_native_tag(const std::vector<unsigned char> &payload,
		std::string &target, std::string &type,
		std::vector<code_vcs_gitpack_native_oid_span> &spans, std::string &err)
	{
		size_t pos = 0;
		bool first = true;

		target.clear();
		type.clear();
		spans.clear();
		err.clear();
		while (pos < payload.size())
		{
			size_t end = pos;
			size_t line_len;

			while (end < payload.size() && payload[end] != '\n') ++end;
			line_len = end - pos;
			if (line_len == 0) break;//blank line: the tag message follows verbatim
			if (first)
			{
				code_vcs_gitpack_native_oid_span span;

				if (line_len != 7 + CODE_VCS_GITPACK_SHA256_HEX ||
					memcmp(&payload[pos], "object ", 7) != 0)
				{
					return code_vcs_gitpack_fail(err,
						"tag payload does not start with an object line");
				}
				if (!code_vcs_gitpack_hex_ok_raw(&payload[pos + 7],
					CODE_VCS_GITPACK_SHA256_HEX))
				{
					return code_vcs_gitpack_fail(err, "invalid tag object name");
				}
				target = code_vcs_lower(std::string((const char *)&payload[pos + 7],
					CODE_VCS_GITPACK_SHA256_HEX));
				span.offset = pos + 7;
				span.sha256 = target;
				spans.push_back(span);
				first = false;
			}
			else if (line_len > 5 && memcmp(&payload[pos], "type ", 5) == 0)
			{
				type.assign((const char *)&payload[pos + 5], line_len - 5);
			}
			if (end >= payload.size()) break;
			pos = end + 1;
		}
		if (target.empty()) return code_vcs_gitpack_fail(err, "tag has no object line");
		if (type.empty()) return code_vcs_gitpack_fail(err, "tag has no type line");
		return 0;
	}

	//replace every recorded 64 hex SHA-256 object name by the mapped 40 hex git object name
	//(the tree payload is rewritten separately because its object name is binary)
	static int code_vcs_gitpack_rewrite_native_oids(
		const std::vector<unsigned char> &payload,
		const std::vector<code_vcs_gitpack_native_oid_span> &spans,
		const std::vector<std::string> &mapped, std::vector<unsigned char> &out,
		std::string &err)
	{
		size_t pos = 0;
		size_t i;

		err.clear();
		out.clear();
		if (spans.size() != mapped.size())
		{
			return code_vcs_gitpack_fail(err, "object name rewrite count mismatch");
		}
		out.reserve(payload.size());
		for (i = 0; i < spans.size(); ++i)
		{
			if (spans[i].offset < pos ||
				spans[i].offset + CODE_VCS_GITPACK_SHA256_HEX > payload.size())
			{
				return code_vcs_gitpack_fail(err, "object name rewrite span out of range");
			}
			if (!code_vcs_gitpack_hex_ok(mapped[i], CODE_VCS_GITPACK_SHA1_HEX))
			{
				return code_vcs_gitpack_fail(err, "invalid mapped SHA-1 object name");
			}
			out.insert(out.end(), payload.begin() + pos, payload.begin() + spans[i].offset);
			out.insert(out.end(), mapped[i].begin(), mapped[i].end());
			pos = spans[i].offset + CODE_VCS_GITPACK_SHA256_HEX;
		}
		out.insert(out.end(), payload.begin() + pos, payload.end());
		return 0;
	}

	//read one .code object and validate its content address and envelope, returning the git
	//object type value and the payload (the pack fallback of read_object is used when the
	//loose file was pruned)
	static int code_vcs_gitpack_export_read(Ccode_vcs_odb &odb, const std::string &sha256,
		int &type, std::vector<unsigned char> &payload, std::string &err)
	{
		std::vector<unsigned char> object;
		std::string type_name;
		std::string digest;
		unsigned long long payload_size = 0;
		size_t offset = 0;

		err.clear();
		type = 0;
		payload.clear();
		if (odb.read_object(sha256, object) != 0)
		{
			return code_vcs_gitpack_fail(err, "can not read object: " + sha256);
		}
		digest = code_vcs_gitpack_sha256_hex(object.empty() ? nullptr : &object[0],
			object.size());
		if (digest != sha256)
		{
			return code_vcs_gitpack_fail(err, "object id mismatch: " + sha256);
		}
		if (code_vcs_parse_header(object, type_name, payload_size, offset) != 0)
		{
			return code_vcs_gitpack_fail(err, "corrupt object: " + sha256);
		}
		if (payload_size > CODE_VCS_GITPACK_MAX_OBJECT)
		{
			return code_vcs_gitpack_fail(err, "object too large: " + sha256);
		}
		if (code_vcs_gitpack_native_type_value(type_name, type) != 0)
		{
			return code_vcs_gitpack_fail(err,
				"unsupported object type " + type_name + ": " + sha256);
		}
		if (payload_size > 0)
		{
			payload.assign(&object[offset], &object[offset] + (size_t)payload_size);
		}
		return 0;
	}

	//traverse one reachable .code object and translate it (and its dependencies) into the git
	//SHA-1 world. The payload is kept in the context until the second phase writes the .git
	//repository, so every failure during translation leaves the target untouched.
	static int code_vcs_gitpack_export_object(code_vcs_gitpack_export_context &ctx,
		const std::string &sha256, std::string &err)
	{
		std::map<std::string, code_vcs_gitpack_export_entry>::iterator it;
		std::vector<unsigned char> payload;
		std::vector<unsigned char> translated;
		std::vector<unsigned char> envelope;
		std::vector<code_vcs_gitpack_native_tree_item> items;
		std::vector<code_vcs_gitpack_native_oid_span> spans;
		std::vector<std::string> parents;
		std::vector<std::string> mapped;
		std::string tree;
		std::string target;
		std::string type_name;
		std::string sha1;
		unsigned char digest[CODE_VCS_GITPACK_SHA1_SIZE];
		int type = 0;
		size_t i;

		err.clear();
		it = ctx.objects.find(sha256);
		if (it != ctx.objects.end())
		{
			if (it->second.state == 2) return 0;
			return code_vcs_gitpack_fail(err, "object dependency cycle at " + sha256);
		}
		if (code_vcs_gitpack_export_read(*ctx.odb, sha256, type, payload, err) != 0)
		{
			return 1;
		}
		{
			code_vcs_gitpack_export_entry pending;

			pending.state = 1;
			pending.type = type;
			pending.sha1.clear();
			ctx.objects[sha256] = pending;
		}
		if (type == (int)CODE_VCS_GITPACK_TYPE_TREE)
		{
			if (code_vcs_gitpack_parse_native_tree(payload, items, err) != 0)
			{
				err = "corrupt tree object " + sha256 + ": " + err;
				return 1;
			}
			translated.reserve(payload.size());
			for (i = 0; i < items.size(); ++i)
			{
				std::vector<unsigned char> raw;
				int expected;

				if (items[i].mode == "160000")
				{
					//P146: gitlink: the target commit is another repository, so there is no
					//.code object to translate; write the recovered 20 byte git object name
					//straight back into the translated git tree
					std::string git_sha1;

					raw.clear();
					if (!code_vcs_gitpack_gitlink_sha1(items[i].sha256, git_sha1) ||
						!code_vcs_hex_to_bytes(git_sha1, raw) ||
						raw.size() != (size_t)CODE_VCS_GITPACK_SHA1_SIZE)
					{
						return code_vcs_gitpack_fail(err,
							"invalid gitlink object name " + items[i].sha256 +
							" in tree " + sha256);
					}
					translated.insert(translated.end(), items[i].mode.begin(),
						items[i].mode.end());
					translated.push_back(' ');
					translated.insert(translated.end(), items[i].name.begin(),
						items[i].name.end());
					translated.push_back(0);
					translated.insert(translated.end(), raw.begin(), raw.end());
					continue;
				}
				if (code_vcs_gitpack_export_object(ctx, items[i].sha256, err) != 0)
				{
					return 1;
				}
				expected = code_vcs_gitpack_export_mode_type(items[i].mode);
				if (expected < 0)
				{
					return code_vcs_gitpack_fail(err, "unsupported tree entry mode " +
						items[i].mode + " in " + sha256);
				}
				if (ctx.objects[items[i].sha256].type != expected)
				{
					return code_vcs_gitpack_fail(err, "tree entry " + items[i].name +
						" in " + sha256 + " points to a non " +
						code_vcs_gitpack_type_name(expected) + " object");
				}
				if (!code_vcs_hex_to_bytes(ctx.objects[items[i].sha256].sha1, raw) ||
					raw.size() != (size_t)CODE_VCS_GITPACK_SHA1_SIZE)
				{
					return code_vcs_gitpack_fail(err,
						"invalid mapped object name for " + items[i].sha256);
				}
				translated.insert(translated.end(), items[i].mode.begin(),
					items[i].mode.end());
				translated.push_back(' ');
				translated.insert(translated.end(), items[i].name.begin(),
					items[i].name.end());
				translated.push_back(0);
				translated.insert(translated.end(), raw.begin(), raw.end());
			}
		}
		else if (type == (int)CODE_VCS_GITPACK_TYPE_COMMIT)
		{
			if (code_vcs_gitpack_parse_native_commit(payload, tree, parents, spans,
				err) != 0)
			{
				err = "corrupt commit object " + sha256 + ": " + err;
				return 1;
			}
			mapped.resize(spans.size());
			for (i = 0; i < spans.size(); ++i)
			{
				int expected = (i == 0) ? (int)CODE_VCS_GITPACK_TYPE_TREE :
					(int)CODE_VCS_GITPACK_TYPE_COMMIT;

				if (code_vcs_gitpack_export_object(ctx, spans[i].sha256, err) != 0)
				{
					return 1;
				}
				if (ctx.objects[spans[i].sha256].type != expected)
				{
					return code_vcs_gitpack_fail(err, "commit " + sha256 +
						" references a non " + code_vcs_gitpack_type_name(expected) +
						" object");
				}
				mapped[i] = ctx.objects[spans[i].sha256].sha1;
			}
			if (code_vcs_gitpack_rewrite_native_oids(payload, spans, mapped, translated,
				err) != 0)
			{
				return 1;
			}
		}
		else if (type == (int)CODE_VCS_GITPACK_TYPE_TAG)
		{
			if (code_vcs_gitpack_parse_native_tag(payload, target, type_name, spans,
				err) != 0)
			{
				err = "corrupt tag object " + sha256 + ": " + err;
				return 1;
			}
			mapped.resize(spans.size());
			for (i = 0; i < spans.size(); ++i)
			{
				if (code_vcs_gitpack_export_object(ctx, spans[i].sha256, err) != 0)
				{
					return 1;
				}
				if (type_name != code_vcs_gitpack_type_name(
					ctx.objects[spans[i].sha256].type))
				{
					return code_vcs_gitpack_fail(err, "tag " + sha256 +
						" type line does not match its target object");
				}
				mapped[i] = ctx.objects[spans[i].sha256].sha1;
			}
			if (code_vcs_gitpack_rewrite_native_oids(payload, spans, mapped, translated,
				err) != 0)
			{
				return 1;
			}
		}
		else
		{
			translated = payload;//blob: the payload bytes stay identical
		}
		if (translated.size() > CODE_VCS_GITPACK_MAX_OBJECT)
		{
			return code_vcs_gitpack_fail(err, "translated object too large: " + sha256);
		}
		if (ctx.total_payload_bytes + (unsigned long long)translated.size() >
			(unsigned long long)CODE_VCS_GITPACK_MAX_TOTAL)
		{
			return code_vcs_gitpack_fail(err,
				"translated payloads too large (max 1 GiB)");
		}
		ctx.total_payload_bytes += (unsigned long long)translated.size();
		if (code_vcs_gitpack_build_envelope(type, translated, envelope) != 0)
		{
			return code_vcs_gitpack_fail(err,
				"can not build the object envelope for " + sha256);
		}
		code_vcs_gitpack_sha1(envelope.empty() ? nullptr : &envelope[0], envelope.size(),
			digest);
		sha1 = code_vcs_gitpack_hex_text(digest, CODE_VCS_GITPACK_SHA1_SIZE);
		it = ctx.objects.find(sha256);
		it->second.sha1 = sha1;
		it->second.payload.swap(translated);
		it->second.state = 2;
		return 0;
	}

	//write one small git text file (config/HEAD/ref) after creating its parent directories
	static int code_vcs_gitpack_export_write_text(const std::string &path,
		const std::string &text, std::string &err)
	{
		std::string parent = code_vcs_parent(path);

		err.clear();
		if (!parent.empty() && code_vcs_make_dirs(parent) != 0)
		{
			return code_vcs_gitpack_fail(err, "can not create directory: " + parent);
		}
		if (code_vcs_write_file(path, text.data(), text.size()) != 0)
		{
			return code_vcs_gitpack_fail(err, "can not write: " + path);
		}
		return 0;
	}

	//write one translated object as .git/objects/<sha1[0:2]>/<sha1[2:]: the file is the zlib
	//(RFC1950) stream of the git envelope, exactly what a standard git object file holds
	static int code_vcs_gitpack_export_write_object(code_vcs_gitpack_export_context &ctx,
		const std::string &git_dir, const std::string &sha256, std::string &err)
	{
		std::map<std::string, code_vcs_gitpack_export_entry>::const_iterator it;
		std::vector<unsigned char> envelope;
		std::string raw;
		std::string frame;
		std::string path;
		std::string dir;

		err.clear();
		it = ctx.objects.find(sha256);
		if (it == ctx.objects.end() || it->second.state != 2)
		{
			return code_vcs_gitpack_fail(err, "untranslated object: " + sha256);
		}
		if (code_vcs_gitpack_build_envelope(it->second.type, it->second.payload,
			envelope) != 0)
		{
			return code_vcs_gitpack_fail(err,
				"can not build the git object envelope for " + sha256);
		}
		if (!envelope.empty()) raw.assign((const char *)&envelope[0], envelope.size());
		if (ctx.deflater->deflate_zlib(raw, frame, err) != 0)
		{
			return code_vcs_gitpack_fail(err, "can not compress git object " +
				it->second.sha1 + ": " + err);
		}
		dir = code_vcs_native_path(git_dir,
			std::string("objects/") + it->second.sha1.substr(0, 2));
		path = code_vcs_join(dir, it->second.sha1.substr(2));
		if (code_vcs_file_exists(path)) return 0;//already written (same object name)
		if (code_vcs_make_dirs(dir) != 0)
		{
			return code_vcs_gitpack_fail(err,
				"can not create git object directory: " + dir);
		}
		if (code_vcs_write_file(path, frame.empty() ? nullptr : frame.data(),
			frame.size()) != 0)
		{
			return code_vcs_gitpack_fail(err, "can not write git object: " +
				it->second.sha1);
		}
		++ctx.written;
		return 0;
	}

	//P128: git index/work tree order is the raw bytes of the '/'-separated path (memcmp
	//semantics, like every git path list), not the host locale or a signed char compare
	static bool code_vcs_gitpack_export_file_less(
		const code_vcs_gitpack_export_file &a, const code_vcs_gitpack_export_file &b)
	{
		size_t size = a.path.size() < b.path.size() ? a.path.size() : b.path.size();
		size_t i;

		for (i = 0; i < size; ++i)
		{
			unsigned char ca = (unsigned char)a.path[i];
			unsigned char cb = (unsigned char)b.path[i];

			if (ca != cb) return ca < cb;
		}
		return a.path.size() < b.path.size();
	}

	//tree entry mode text -> DIRC index mode value; 0 when the mode is not indexable
	//(the directory mode "40000" is recursed instead and never enters the index)
	static unsigned int code_vcs_gitpack_export_index_mode(const std::string &mode)
	{
		if (mode == "100644") return 0100644u;
		if (mode == "100755") return 0100755u;
		if (mode == "120000") return 0120000u;
		if (mode == "160000") return 0160000u;
		return 0;
	}

	//P128: flatten one translated HEAD commit tree into the file list of the DIRC index and
	//of the optional work tree. Directories are recursed (depth capped), a symlink is kept
	//as an index entry but its work tree materialization is refused, and a P146 gitlink is
	//kept as a 0160000 index entry with the recovered 20 byte name while its work tree
	//materialization is skipped; the native tree payload is re-read because the translated
	//context keeps no mode text.
	static int code_vcs_gitpack_export_collect_tree(code_vcs_gitpack_export_context &ctx,
		const std::string &sha256, const std::string &prefix,
		std::vector<code_vcs_gitpack_export_file> &files, int depth, std::string &err)
	{
		std::map<std::string, code_vcs_gitpack_export_entry>::const_iterator it;
		std::vector<unsigned char> payload;
		std::vector<code_vcs_gitpack_native_tree_item> items;
		int type = 0;
		size_t i;

		err.clear();
		if (depth > CODE_VCS_MAX_DEPTH)
		{
			return code_vcs_gitpack_fail(err, "tree too deep: " + sha256);
		}
		if (code_vcs_gitpack_export_read(*ctx.odb, sha256, type, payload, err) != 0)
		{
			return 1;
		}
		if (type != (int)CODE_VCS_GITPACK_TYPE_TREE)
		{
			return code_vcs_gitpack_fail(err, "not a tree object: " + sha256);
		}
		if (code_vcs_gitpack_parse_native_tree(payload, items, err) != 0)
		{
			err = "corrupt tree object " + sha256 + ": " + err;
			return 1;
		}
		for (i = 0; i < items.size(); ++i)
		{
			std::string path = prefix.empty() ? items[i].name :
				prefix + "/" + items[i].name;
			int mode_type = code_vcs_gitpack_export_mode_type(items[i].mode);

			if (items[i].name == "." || items[i].name == "..")
			{
				return code_vcs_gitpack_fail(err,
					"tree entry name is not a safe path: " + items[i].name);
			}
			if (mode_type == (int)CODE_VCS_GITPACK_TYPE_TREE)
			{
				if (code_vcs_gitpack_export_collect_tree(ctx, items[i].sha256, path,
					files, depth + 1, err) != 0)
				{
					return 1;
				}
				continue;
			}
			{
				code_vcs_gitpack_export_file file;

				file.path = path;
				file.mode = items[i].mode;
				file.index_mode = code_vcs_gitpack_export_index_mode(items[i].mode);
				if (file.index_mode == 0)
				{
					return code_vcs_gitpack_fail(err,
						"unsupported tree entry mode " + items[i].mode + " in " + path);
				}
				if (items[i].mode == "160000")
				{
					//P146: gitlink: no .code object exists for the target commit; the index
					//entry carries the recovered git object name and the work tree skips it
					if (!code_vcs_gitpack_gitlink_sha1(items[i].sha256, file.sha1))
					{
						return code_vcs_gitpack_fail(err,
							"invalid gitlink object name for " + path);
					}
					file.sha256 = items[i].sha256;
					files.push_back(file);
					continue;
				}
				it = ctx.objects.find(items[i].sha256);
				if (it == ctx.objects.end() || it->second.state != 2)
				{
					return code_vcs_gitpack_fail(err,
						"untranslated tree entry: " + path);
				}
				file.sha1 = it->second.sha1;
				file.sha256 = items[i].sha256;
				files.push_back(file);
			}
		}
		return 0;
	}

	//P128: sort the flattened HEAD tree into git index order and reject a duplicate path
	//(two tree entries that flatten to one path would make the index ambiguous) or a path
	//the DIRC layer can not store
	static int code_vcs_gitpack_export_sort_files(
		std::vector<code_vcs_gitpack_export_file> &files, std::string &err)
	{
		size_t i;

		err.clear();
		std::sort(files.begin(), files.end(), code_vcs_gitpack_export_file_less);
		for (i = 0; i < files.size(); ++i)
		{
			if (files[i].path.size() > CODE_VCS_MAX_PATH)
			{
				return code_vcs_gitpack_fail(err, "tree path too long: " +
					files[i].path.substr(0, 64) + "...");
			}
			if (i > 0 && files[i].path == files[i - 1].path)
			{
				return code_vcs_gitpack_fail(err,
					"duplicate tree path: " + files[i].path);
			}
		}
		return 0;
	}

	//P128: read the tree of the exported HEAD commit (the branch .git/HEAD was pointed at,
	//or the tag target for a tags-only detached HEAD)
	static int code_vcs_gitpack_export_head_tree(code_vcs_gitpack_export_context &ctx,
		const std::string &commit_sha256, std::string &tree_sha256, std::string &err)
	{
		std::vector<unsigned char> payload;
		std::vector<code_vcs_gitpack_native_oid_span> spans;
		std::vector<std::string> parents;
		std::string tree;
		int type = 0;

		err.clear();
		tree_sha256.clear();
		if (code_vcs_gitpack_export_read(*ctx.odb, commit_sha256, type, payload, err) != 0)
		{
			return 1;
		}
		if (type != (int)CODE_VCS_GITPACK_TYPE_COMMIT)
		{
			return code_vcs_gitpack_fail(err,
				"exported HEAD is not a commit: " + commit_sha256);
		}
		if (code_vcs_gitpack_parse_native_commit(payload, tree, parents, spans, err) != 0)
		{
			return code_vcs_gitpack_fail(err, "corrupt commit object " + commit_sha256 +
				": " + err);
		}
		tree_sha256 = tree;
		return 0;
	}

	//P128/P146: --worktree materializes regular files only: an imported symlink is refused
	//(and so are the repository metadata paths / a smuggled host separator) before the
	//first .git byte is written, so a failed export leaves the target untouched; a gitlink
	//is not an error - the target commit is another repository, so the path is skipped
	static int code_vcs_gitpack_export_check_worktree(
		const std::vector<code_vcs_gitpack_export_file> &files, std::string &err)
	{
		size_t i;

		err.clear();
		for (i = 0; i < files.size(); ++i)
		{
			std::string first = files[i].path;
			size_t slash = first.find('/');

			if (slash != std::string::npos) first.erase(slash);
			if (code_vcs_lower(first) == ".git")
			{
				return code_vcs_gitpack_fail(err,
					"HEAD tree contains a .git path: " + files[i].path);
			}
			if (files[i].mode != "100644" && files[i].mode != "100755" &&
				files[i].mode != "160000")
			{
				return code_vcs_gitpack_fail(err,
					"work tree export supports regular files only: " + files[i].path +
					" (" + files[i].mode + ")");
			}
			if (code_vcs_is_repo_internal_path(files[i].path))
			{
				return code_vcs_gitpack_fail(err,
					"work tree path is reserved: " + files[i].path);
			}
			if (!code_vcs_is_safe_worktree_path(files[i].path))
			{
				return code_vcs_gitpack_fail(err,
					"invalid work tree path: " + files[i].path);
			}
		}
		return 0;
	}

	//P128: write <git-dir>/index as a standard DIRC version 2 index of the flattened HEAD
	//tree: 20 byte SHA-1 object names (the export target is always a SHA-1 repository),
	//stage 0, paths in raw byte order and the trailing SHA-1 checksum.
	//P144: the stat cache of every entry is files[i].stat - all zero for an export
	//without --worktree or with --no-stat (the byte compatible P128 index), the real
	//work tree stat with --worktree, so git status does not rehash every file
	static int code_vcs_gitpack_export_write_index(Ccode_vcs &vcs,
		const std::string &git_dir,
		const std::vector<code_vcs_gitpack_export_file> &files, std::string &err)
	{
		std::vector<code_vcs_index_entry> entries;
		size_t i;

		err.clear();
		entries.reserve(files.size());
		for (i = 0; i < files.size(); ++i)
		{
			code_vcs_index_entry entry;

			entry.path = files[i].path;
			entry.oid = files[i].sha1;//40 hex => the DIRC writer uses the 20 byte oid width
			entry.mode = files[i].index_mode;
			entry.stage = 0;
			entry.stat = files[i].stat;//P144: zero unless --worktree recorded real stat
			entries.push_back(entry);
		}
		if (code_vcs_make_dirs(git_dir) != 0)
		{
			return code_vcs_gitpack_fail(err,
				"can not create git directory: " + git_dir);
		}
		if (vcs.index.save_binary_index(code_vcs_join(git_dir, "index"), entries) != 0)
		{
			return code_vcs_gitpack_fail(err, "can not write .git/index");
		}
		return 0;
	}

#if WINDOWS_OS
	//P144: FILETIME (100 ns ticks since 1601-01-01) -> 100 ns ticks since the Unix
	//epoch; a pre-epoch time saturates to 0 (the index v2 words are u32 anyway)
	static unsigned long long code_vcs_gitpack_export_filetime(const FILETIME &ft)
	{
		static const unsigned long long epoch = 116444736000000000ull;//1601 -> 1970
		unsigned long long ticks = ((unsigned long long)ft.dwHighDateTime << 32) |
			(unsigned long long)ft.dwLowDateTime;

		if (ticks <= epoch) return 0;
		return ticks - epoch;
	}
#endif

	//P144: one DIRC v2 stat cache value of a materialized work tree file. Windows mirrors
	//what Git for Windows records for the same file: creation time -> ctime, last write
	//time -> mtime with the FILETIME 100 ns precision, dev/ino/uid/gid 0 and the u32 file
	//size (GetFileAttributesExA is used because the mingw struct stat carries only whole
	//seconds). POSIX uses stat() and the nanosecond timespec fields. The zeroed block is
	//the legacy P128 stat cache, so the absence of --worktree keeps the old index bytes.
	static int code_vcs_gitpack_export_stat_file(const std::string &path,
		code_vcs_index_stat &info, std::string &err)
	{
		err.clear();
		info = code_vcs_index_stat();
#if WINDOWS_OS
		{
			WIN32_FILE_ATTRIBUTE_DATA data;
			unsigned long long ctime_ticks;
			unsigned long long mtime_ticks;
			unsigned long long size;

			if (GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &data) == 0)
			{
				return code_vcs_gitpack_fail(err,
					"can not stat work tree file: " + path);
			}
			if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
			{
				return code_vcs_gitpack_fail(err,
					"work tree stat is not a regular file: " + path);
			}
			ctime_ticks = code_vcs_gitpack_export_filetime(data.ftCreationTime);
			mtime_ticks = code_vcs_gitpack_export_filetime(data.ftLastWriteTime);
			info.ctime_sec = (unsigned int)(ctime_ticks / 10000000ull);
			info.ctime_nsec = (unsigned int)((ctime_ticks % 10000000ull) * 100ull);
			info.mtime_sec = (unsigned int)(mtime_ticks / 10000000ull);
			info.mtime_nsec = (unsigned int)((mtime_ticks % 10000000ull) * 100ull);
			size = ((unsigned long long)data.nFileSizeHigh << 32) | data.nFileSizeLow;
			info.size = (unsigned int)size;
		}
#else
		{
			struct stat st;

			if (stat(path.c_str(), &st) != 0)
			{
				return code_vcs_gitpack_fail(err,
					"can not stat work tree file: " + path);
			}
			if (!S_ISREG(st.st_mode))
			{
				return code_vcs_gitpack_fail(err,
					"work tree stat is not a regular file: " + path);
			}
			info.ctime_sec = (unsigned int)st.st_ctime;
			info.ctime_nsec = (unsigned int)st.st_ctim.tv_nsec;
			info.mtime_sec = (unsigned int)st.st_mtime;
			info.mtime_nsec = (unsigned int)st.st_mtim.tv_nsec;
			info.dev = (unsigned int)st.st_dev;
			info.ino = (unsigned int)st.st_ino;
			info.uid = (unsigned int)st.st_uid;
			info.gid = (unsigned int)st.st_gid;
			info.size = (unsigned int)st.st_size;
		}
#endif
		return 0;
	}

	//P128: materialize the flattened HEAD tree into the work tree (never into .git): every
	//file payload is the translated blob already held by the context, written through the
	//same temporary file + atomic rename helper as checkout; a P146 gitlink is skipped
	//because there is no blob to write (the DIRC entry still records its stat as zero)
	//P144: after a file is materialized (and its executable bit is set) its real stat is
	//recorded, so the DIRC index written afterwards lets git skip the full content rehash
	static int code_vcs_gitpack_export_write_worktree(code_vcs_gitpack_export_context &ctx,
		Ccode_vcs &vcs, const std::string &target,
		std::vector<code_vcs_gitpack_export_file> &files, bool real_stat,
		std::string &err)
	{
		std::map<std::string, code_vcs_gitpack_export_entry>::const_iterator it;
		size_t i;

		err.clear();
		for (i = 0; i < files.size(); ++i)
		{
			std::string full;

			//P146: a gitlink has no blob to materialize: the path is skipped, only the
			//DIRC 0160000 entry is written
			if (files[i].mode == "160000") continue;
			full = code_vcs_native_path(target, files[i].path);
			it = ctx.objects.find(files[i].sha256);
			if (it == ctx.objects.end() || it->second.state != 2)
			{
				return code_vcs_gitpack_fail(err,
					"untranslated work tree blob: " + files[i].path);
			}
			if (vcs.tree.write_worktree_file(full, it->second.payload) != 0)
			{
				return code_vcs_gitpack_fail(err,
					"can not materialize work tree file: " + files[i].path);
			}
#if LINUX_OS
			if (files[i].mode == "100755" && chmod(full.c_str(), 0755) != 0)
			{
				return code_vcs_gitpack_fail(err,
					"can not set the executable bit: " + files[i].path);
			}
#endif
			if (real_stat &&
				code_vcs_gitpack_export_stat_file(full, files[i].stat, err) != 0)
			{
				return 1;
			}
		}
		return 0;
	}

	//P128: peel an annotated tag chain (tag -> maybe tag -> object) down to the first
	//non-tag object, following the SHA-256 object names of the .code store; the returned
	//40 hex value is the "^<peeled>" value git packed-refs records after the tag line
	static int code_vcs_gitpack_export_peel(code_vcs_gitpack_export_context &ctx,
		const std::string &sha256, std::string &sha1, std::string &err)
	{
		std::string cur = sha256;
		int depth;

		err.clear();
		sha1.clear();
		for (depth = 0; depth <= CODE_VCS_GITPACK_MAX_TAG_PEEL; ++depth)
		{
			std::map<std::string, code_vcs_gitpack_export_entry>::const_iterator it =
				ctx.objects.find(cur);

			if (it == ctx.objects.end() || it->second.state != 2)
			{
				return code_vcs_gitpack_fail(err,
					"untranslated tag target: " + cur);
			}
			if (it->second.type != (int)CODE_VCS_GITPACK_TYPE_TAG)
			{
				sha1 = it->second.sha1;
				return 0;
			}
			{
				std::vector<unsigned char> payload;
				std::vector<code_vcs_gitpack_native_oid_span> spans;
				std::string target;
				std::string type_name;
				int type = 0;

				if (code_vcs_gitpack_export_read(*ctx.odb, cur, type, payload,
					err) != 0)
				{
					return 1;
				}
				if (code_vcs_gitpack_parse_native_tag(payload, target, type_name,
					spans, err) != 0)
				{
					return code_vcs_gitpack_fail(err, "corrupt tag object " + cur +
						": " + err);
				}
				cur = target;
			}
		}
		return code_vcs_gitpack_fail(err, "tag chain too deep: " + sha256);
	}

	//P128: "<git-dir>/packed-refs": the standard sorted header, one "<sha1> <ref>" line per
	//refs/heads/* and refs/tags/* and one "^<peeled sha1>" line after every annotated tag
	static int code_vcs_gitpack_export_write_packed_refs(
		code_vcs_gitpack_export_context &ctx, const std::string &git_dir,
		const std::map<std::string, std::string> &heads,
		const std::map<std::string, std::string> &tags, std::string &err)
	{
		std::string text = "# pack-refs with: peeled fully-peeled sorted\n";
		std::map<std::string, std::string>::const_iterator it;

		err.clear();
		for (it = heads.begin(); it != heads.end(); ++it)
		{
			std::map<std::string, code_vcs_gitpack_export_entry>::const_iterator entry =
				ctx.objects.find(it->second);

			if (entry == ctx.objects.end() || entry->second.state != 2)
			{
				return code_vcs_gitpack_fail(err,
					"untranslated branch target: " + it->first);
			}
			text += entry->second.sha1 + " refs/heads/" + it->first + "\n";
		}
		for (it = tags.begin(); it != tags.end(); ++it)
		{
			std::map<std::string, code_vcs_gitpack_export_entry>::const_iterator entry =
				ctx.objects.find(it->second);
			std::string peeled;

			if (entry == ctx.objects.end() || entry->second.state != 2)
			{
				return code_vcs_gitpack_fail(err,
					"untranslated tag target: " + it->first);
			}
			text += entry->second.sha1 + " refs/tags/" + it->first + "\n";
			if (entry->second.type != (int)CODE_VCS_GITPACK_TYPE_TAG) continue;
			if (code_vcs_gitpack_export_peel(ctx, it->second, peeled, err) != 0)
			{
				return 1;
			}
			text += "^" + peeled + "\n";
		}
		return code_vcs_gitpack_export_write_text(
			code_vcs_join(git_dir, "packed-refs"), text, err);
	}

	//------------------------------------------------------------------------------
	//Ccode_vcs_gitpack: command methods
	//------------------------------------------------------------------------------

	int Ccode_vcs_gitpack::cmd_import_git(std::vector<std::string> &args,
		Ccode_vcs &vcs)
	{
		std::string git_arg;
		std::string git_dir;
		std::string pack_dir;
		std::string work_root;
		std::string err;
		std::string init_err;
		std::string map_path;
		std::string default_branch;
		std::string imported_head_text;
		bool dry_run = false;
		bool created = false;
		code_vcs_gitpack_context ctx;
		code_vcs_gitpack_refs refs;
		std::map<std::string, std::string> import_map;
		std::map<std::string, code_vcs_gitpack_translation> translations;
		Ccode_vcs_pack inflater;
		std::vector<std::string> names;
		std::vector<int> is_dir;
		size_t i;
		unsigned long long trees = 0;
		unsigned long long commits = 0;
		unsigned long long tags = 0;
		unsigned long long ref_count = 0;

		for (i = 1; i < args.size(); ++i)
		{
			if (args[i] == "--dry-run")
			{
				dry_run = true;
			}
			else if (!args[i].empty() && args[i][0] == '-')
			{
				code_vcs_error("unknown option: " + args[i]);
				code_vcs_error("usage: import-git [--dry-run] <git-dir>");
				return 1;
			}
			else if (git_arg.empty())
			{
				git_arg = args[i];
			}
			else
			{
				code_vcs_error("usage: import-git [--dry-run] <git-dir>");
				return 1;
			}
		}
		if (git_arg.empty())
		{
			code_vcs_error("usage: import-git [--dry-run] <git-dir>");
			return 1;
		}
		//locate the git directory: a work tree ("<dir>/.git/objects/pack"), a .git directory
		//(".../objects/pack") or a bare repository; work_root receives .code when a new
		//storage has to be created
		{
			std::string probe = git_arg;

			if (!code_vcs_is_abs(probe))
			{
				probe = code_vcs_join(this->cwd.empty() ? vcs.cwd : this->cwd, probe);
			}
			probe = code_vcs_normalize(probe);
			if (code_vcs_dir_exists(code_vcs_native_path(probe, "objects/pack")))
			{
				git_dir = probe;
			}
			else if (code_vcs_dir_exists(code_vcs_native_path(probe,
				".git/objects/pack")))
			{
				git_dir = code_vcs_native_path(probe, ".git");
			}
			else if (code_vcs_file_exists(code_vcs_native_path(probe, ".git")))
			{
				code_vcs_error("linked git work tree metadata is not supported: " + probe);
				return 1;
			}
			else
			{
				code_vcs_error("not a git repository: " + probe);
				return 1;
			}
		}
		{
			std::string parent = code_vcs_parent(git_dir);
			size_t sep = git_dir.find_last_of("/\\");
			std::string base = (sep == std::string::npos) ? git_dir :
				git_dir.substr(sep + 1);

			if (code_vcs_lower(base) == ".git") work_root = parent;
			else work_root = git_dir;//a bare repository is imported next to its own .code
		}
		ctx.inflater = &inflater;
		ctx.total_pack_bytes = 0;
		ctx.total_payload_bytes = 0;
		//every *.idx of <git-dir>/objects/pack plus its *.pack (SHA-1 checksums, CRC32,
		//contiguous offsets, zlib streams and delta chains are validated here)
		pack_dir = code_vcs_native_path(git_dir, "objects/pack");
		if (!code_vcs_dir_exists(pack_dir) ||
			code_vcs_list_dir(pack_dir, names, is_dir) != 0)
		{
			code_vcs_error("no git pack found: " + pack_dir);
			return 1;
		}
		{
			std::vector<std::string> idx_files;

			for (i = 0; i < names.size(); ++i)
			{
				if (is_dir[i]) continue;
				if (names[i].size() < 4) continue;
				if (code_vcs_lower(names[i].substr(names[i].size() - 4)) != ".idx")
				{
					continue;
				}
				idx_files.push_back(code_vcs_join(pack_dir, names[i]));
			}
			if (idx_files.empty())
			{
				code_vcs_error("no git pack found: " + pack_dir);
				return 1;
			}
			std::sort(idx_files.begin(), idx_files.end());
			for (i = 0; i < idx_files.size(); ++i)
			{
				std::vector<code_vcs_gitpack_index_entry> index_entries;
				std::string index_pack_sha1;
				code_vcs_gitpack_pack pack;

				pack.idx_path = idx_files[i];
				pack.pack_path = code_vcs_gitpack_pack_path_of(pack.idx_path);
				if (!code_vcs_file_exists(pack.pack_path))
				{
					code_vcs_error("invalid git pack: git pack index without its pack: " +
						pack.idx_path);
					return 1;
				}
				if (code_vcs_gitpack_load_index(vcs.odb, pack.idx_path,
					index_entries, index_pack_sha1, err) != 0)
				{
					code_vcs_error("invalid git pack: " + err);
					return 1;
				}
				if (code_vcs_gitpack_load_pack(vcs.odb, index_entries,
					index_pack_sha1, pack, err) != 0)
				{
					code_vcs_error("invalid git pack: " + err);
					return 1;
				}
				ctx.total_pack_bytes += (unsigned long long)pack.bytes.size();
				if (ctx.total_pack_bytes >
					(unsigned long long)CODE_VCS_GITPACK_MAX_TOTAL)
				{
					code_vcs_error("invalid git pack: git packs too large (max 1 GiB)");
					return 1;
				}
				ctx.packs.push_back(pack);
			}
		}
		{
			size_t pack;
			size_t entry;

			for (pack = 0; pack < ctx.packs.size(); ++pack)
			{
				for (entry = 0; entry < ctx.packs[pack].entries.size(); ++entry)
				{
					const std::string &sha1 = ctx.packs[pack].entries[entry].sha1;

					if (ctx.objects.find(sha1) == ctx.objects.end())
					{
						code_vcs_gitpack_object_ref ref;

						ref.pack = pack;
						ref.entry = entry;
						ctx.objects[sha1] = ref;
					}
				}
			}
		}
		if (ctx.objects.empty())
		{
			code_vcs_error("invalid git pack: the git pack contains no object");
			return 1;
		}
		{
			size_t pack;
			size_t entry;

			for (pack = 0; pack < ctx.packs.size(); ++pack)
			{
				for (entry = 0; entry < ctx.packs[pack].entries.size(); ++entry)
				{
					if (code_vcs_gitpack_resolve(ctx, pack, entry, 0, err) != 0)
					{
						code_vcs_error("invalid git pack: " + err);
						return 1;
					}
				}
			}
		}
		{
			size_t pack;
			size_t entry;

			for (pack = 0; pack < ctx.packs.size(); ++pack)
			{
				for (entry = 0; entry < ctx.packs[pack].entries.size(); ++entry)
				{
					const code_vcs_gitpack_entry &entry_data =
						ctx.packs[pack].entries[entry];
					std::map<std::string, code_vcs_gitpack_object_ref>::const_iterator
						canonical = ctx.objects.find(entry_data.sha1);

					if (canonical->second.pack == pack &&
						canonical->second.entry == entry)
					{
						continue;
					}
					//the same object may live in more than one pack: both resolutions must
					//agree byte for byte, otherwise one of the packs is corrupt
					{
						const code_vcs_gitpack_entry &first =
							ctx.packs[canonical->second.pack].entries[
								canonical->second.entry];

						if (first.object_type != entry_data.object_type ||
							first.payload != entry_data.payload)
						{
							code_vcs_error("invalid git pack: duplicated object " +
								entry_data.sha1 +
								" differs between git packs");
							return 1;
						}
					}
				}
			}
		}
		if (code_vcs_gitpack_collect_refs(git_dir, refs, err) != 0)
		{
			code_vcs_error(err);
			return 1;
		}
		{
			std::map<std::string, std::string>::const_iterator it;

			for (it = refs.heads.begin(); it != refs.heads.end(); ++it)
			{
				std::map<std::string, code_vcs_gitpack_object_ref>::const_iterator
					object_it = ctx.objects.find(it->second);

				if (object_it == ctx.objects.end())
				{
					code_vcs_error("git branch " + it->first +
						" points to a missing object: " + it->second);
					return 1;
				}
				if (ctx.packs[object_it->second.pack].entries[
					object_it->second.entry].object_type !=
					(int)CODE_VCS_GITPACK_TYPE_COMMIT)
				{
					code_vcs_error("git branch " + it->first +
						" does not point to a commit: " + it->second);
					return 1;
				}
			}
			for (it = refs.tags.begin(); it != refs.tags.end(); ++it)
			{
				if (ctx.objects.find(it->second) == ctx.objects.end())
				{
					code_vcs_error("git tag " + it->first +
						" points to a missing object: " + it->second);
					return 1;
				}
			}
			if (!refs.head_sha1.empty() &&
				ctx.objects.find(refs.head_sha1) == ctx.objects.end())
			{
				code_vcs_warn("detached git HEAD points to a missing object: " +
					refs.head_sha1);
				refs.head_sha1.clear();
			}
		}
		{
			std::map<std::string, code_vcs_gitpack_object_ref>::const_iterator it;

			for (it = ctx.objects.begin(); it != ctx.objects.end(); ++it)
			{
				if (code_vcs_gitpack_validate_object(ctx, it->first, err) != 0)
				{
					code_vcs_error("invalid git pack: " + err);
					return 1;
				}
			}
		}
		{
			std::map<std::string, code_vcs_gitpack_object_ref>::const_iterator it;

			for (it = ctx.objects.begin(); it != ctx.objects.end(); ++it)
			{
				int type = ctx.packs[it->second.pack].entries[
					it->second.entry].object_type;

				if (type == (int)CODE_VCS_GITPACK_TYPE_TREE) ++trees;
				else if (type == (int)CODE_VCS_GITPACK_TYPE_COMMIT) ++commits;
				else if (type == (int)CODE_VCS_GITPACK_TYPE_TAG) ++tags;
			}
		}
		if (dry_run)
		{
			printf("vcs_import_git=ok objects=%llu dry_run=1\n",
				(unsigned long long)ctx.objects.size());
			return 0;
		}
		//the target .code repository: the current repository when there is one, otherwise a
		//skeleton next to the git work tree (a fresh .code is pointed at the imported branch)
		if (!vcs.find_repo())
		{
			if (code_vcs_init_bare_repo(work_root, init_err) != 0)
			{
				code_vcs_error(init_err);
				return 1;
			}
			vcs.repo_root = work_root;
			vcs.repo_dir = code_vcs_join(work_root, ".code");
			vcs.sync_repo();
			created = true;
		}
		map_path = code_vcs_native_path(vcs.repo_dir, CODE_VCS_GITPACK_IMPORT_MAP);
		if (code_vcs_gitpack_load_map(vcs.odb, map_path, import_map, err) != 0)
		{
			code_vcs_error(err);
			return 1;
		}
		code_vcs_gitpack_preload_translations(vcs.odb, import_map, ctx.objects,
			translations);
		{
			std::map<std::string, code_vcs_gitpack_object_ref>::const_iterator it;

			for (it = ctx.objects.begin(); it != ctx.objects.end(); ++it)
			{
				if (code_vcs_gitpack_translate_object(ctx, vcs.odb, it->first,
					translations, err) != 0)
				{
					code_vcs_error("invalid git pack: " + err);
					return 1;
				}
			}
		}
		{
			std::map<std::string, code_vcs_gitpack_translation>::const_iterator it;

			for (it = translations.begin(); it != translations.end(); ++it)
			{
				if (it->second.state != 2 || it->second.sha256.empty())
				{
					code_vcs_error("invalid git pack: translation incomplete: " +
						it->first);
					return 1;
				}
				import_map[it->first] = it->second.sha256;
			}
		}
		if (!refs.head_ref.empty() &&
			refs.heads.find(refs.head_ref) != refs.heads.end())
		{
			default_branch = refs.head_ref;
		}
		else if (!refs.heads.empty())
		{
			default_branch = refs.heads.begin()->first;
		}
		{
			std::map<std::string, std::string>::const_iterator it;

			for (it = refs.heads.begin(); it != refs.heads.end(); ++it)
			{
				const std::string sha = translations[it->second].sha256;

				if (code_vcs_gitpack_write_ref(vcs.repo_dir,
					"refs/imported/" + it->first, sha, 1, err) != 0)
				{
					code_vcs_error(err);
					return 1;
				}
				//compatibility ref so "checkout imported/<branch>" resolves (never replaces
				//an existing branch: a different value is reported and kept)
				if (code_vcs_gitpack_write_ref(vcs.repo_dir,
					"refs/heads/imported/" + it->first, sha, 0, err) != 0)
				{
					code_vcs_error(err);
					return 1;
				}
				++ref_count;
			}
			for (it = refs.tags.begin(); it != refs.tags.end(); ++it)
			{
				const std::string sha = translations[it->second].sha256;

				if (code_vcs_gitpack_write_ref(vcs.repo_dir,
					"refs/imported/tags/" + it->first, sha, 1, err) != 0)
				{
					code_vcs_error(err);
					return 1;
				}
				++ref_count;
			}
		}
		if (!default_branch.empty())
		{
			imported_head_text = "ref: refs/imported/" + default_branch + "\n";
		}
		else if (!refs.head_sha1.empty() &&
			translations.find(refs.head_sha1) != translations.end())
		{
			imported_head_text = translations[refs.head_sha1].sha256 + "\n";
		}
		else
		{
			imported_head_text = "ref: refs/imported/master\n";
		}
		if (code_vcs_gitpack_write_head_file(vcs.repo_dir,
			CODE_VCS_GITPACK_IMPORTED_HEAD, imported_head_text, err) != 0)
		{
			code_vcs_error(err);
			return 1;
		}
		if (created)
		{
			//only a .code created by this command gets its HEAD pointed at the import
			//(an existing .code/HEAD is never overwritten)
			if (code_vcs_gitpack_write_head_file(vcs.repo_dir, "HEAD",
				imported_head_text, err) != 0)
			{
				code_vcs_error(err);
				return 1;
			}
		}
		if (code_vcs_gitpack_write_map(map_path, import_map, err) != 0)
		{
			code_vcs_error(err);
			return 1;
		}
		printf("vcs_import_git=ok objects=%llu trees=%llu commits=%llu tags=%llu "
			"refs=%llu map=%s\n", (unsigned long long)ctx.objects.size(), trees, commits,
			tags, ref_count, map_path.c_str());
		return 0;
	}

	//P127: "export-git <dir> [--ref <ref>]" writes a standard git repository out of the
	//current .code repository. Every object reachable from refs/heads/* and refs/tags/* is
	//translated back into the git SHA-1 world (see the reverse export section above), then
	//deflated as a standard zlib stream and written as .git/objects/<2>/<38>; refs/heads/*,
	//refs/tags/*, .git/HEAD and a minimal .git/config are written too. The target directory
	//must not exist or be empty. --ref selects the branch .git/HEAD points at (default: the
	//.code HEAD branch, else master, else the first branch; a tags-only history detaches HEAD
	//at the first tag commit).
	//P128: the command always writes <dir>/.git/index (a DIRC version 2 index of the exported
	//HEAD commit tree; see Ccode_vcs_index::save_binary_index), --packed-refs writes the
	//refs to .git/packed-refs (annotated tags get a "^<peeled>" line) and --worktree
	//materializes the HEAD commit tree into <dir> as regular files.
	//P144: the index stat cache follows a stat policy option: with --worktree the default
	//records the real stat of every materialized file (ctime/mtime/dev/ino/uid/gid/size,
	//so git status does not rehash the files), --no-stat keeps the P128 all zero cache and
	//is the byte compatible legacy mode; without --worktree no real stat exists and the
	//cache stays zero too. Output:
	//"vcs_export_git=ok objects=N refs=R head=<oid40> index=<E> worktree=<W>
	//packed_refs=<P> stat=real|zero" with E=1 and W/P 0/1 (the P127/P128 prefix and field
	//order are preserved, stat is appended); every failure is
	//"vcs_error: export git: <detail>" and exit 1.
	int Ccode_vcs_gitpack::cmd_export_git(std::vector<std::string> &args,
		Ccode_vcs &vcs)
	{
		std::string target_arg;
		std::string ref_arg;
		std::string target;
		std::string git_dir;
		std::string cwd;
		std::string err;
		std::string head_ref;
		std::string head_sha;
		std::string default_branch;
		std::string head_sha1;
		std::string head_commit_sha256;
		std::string head_tree_sha256;
		bool packed_refs = false;
		bool worktree = false;
		bool no_stat = false;
		bool real_stat = false;
		std::map<std::string, std::string> heads;
		std::map<std::string, std::string> tags;
		std::map<std::string, std::string>::const_iterator lit;
		std::map<std::string, code_vcs_gitpack_export_entry>::const_iterator it;
		code_vcs_gitpack_export_context ctx;
		Ccode_vcs_pack deflater;
		std::vector<std::string> names;
		std::vector<int> is_dir;
		std::vector<code_vcs_gitpack_export_file> head_files;
		size_t i;

		err.clear();
		for (i = 1; i < args.size(); ++i)
		{
			const std::string &a = args[i];

			if (a == "--ref")
			{
				if (!ref_arg.empty() || i + 1 >= args.size() || args[i + 1].empty())
				{
					return code_vcs_gitpack_export_fail(
						"usage: export-git <dir> [--ref <ref>] [--packed-refs] [--worktree] [--no-stat]");
				}
				ref_arg = args[++i];
			}
			else if (a.size() > 6 && a.compare(0, 6, "--ref=") == 0)
			{
				if (!ref_arg.empty())
				{
					return code_vcs_gitpack_export_fail(
						"usage: export-git <dir> [--ref <ref>] [--packed-refs] [--worktree] [--no-stat]");
				}
				ref_arg = a.substr(6);
			}
			else if (a == "--packed-refs")
			{
				packed_refs = true;
			}
			else if (a == "--worktree")
			{
				worktree = true;
			}
			else if (a == "--no-stat")
			{
				//P144: explicit P128 behavior: write the all zero index stat cache even
				//when --worktree materialized the files (no value, like --worktree)
				no_stat = true;
			}
			else if (!a.empty() && a[0] == '-')
			{
				return code_vcs_gitpack_export_fail("unknown option: " + a);
			}
			else if (target_arg.empty())
			{
				target_arg = a;
			}
			else
			{
				return code_vcs_gitpack_export_fail(
					"usage: export-git <dir> [--ref <ref>] [--packed-refs] [--worktree] [--no-stat]");
			}
		}
		if (target_arg.empty())
		{
			return code_vcs_gitpack_export_fail(
				"usage: export-git <dir> [--ref <ref>] [--packed-refs] [--worktree] [--no-stat]");
		}
		cwd = vcs.cwd.empty() ? this->cwd : vcs.cwd;
		if (cwd.empty())
		{
			return code_vcs_gitpack_export_fail(
				"can not get current working directory");
		}
		target = code_vcs_is_abs(target_arg) ? code_vcs_normalize(target_arg) :
			code_vcs_normalize(code_vcs_join(cwd, target_arg));
		if (target.empty())
		{
			return code_vcs_gitpack_export_fail("invalid target directory: " +
				target_arg);
		}
		if (!vcs.find_repo())
		{
			return code_vcs_gitpack_export_fail(
				"not a repository (no .code directory from " + cwd + ")");
		}
		if (code_vcs_gitpack_export_path_under(target, vcs.repo_dir))
		{
			return code_vcs_gitpack_export_fail(
				"target directory is inside the .code repository: " + target);
		}
		if (code_vcs_file_exists(target) && !code_vcs_dir_exists(target))
		{
			return code_vcs_gitpack_export_fail(
				"target path is not a directory: " + target);
		}
		if (code_vcs_dir_exists(target))
		{
			if (code_vcs_list_dir(target, names, is_dir) != 0)
			{
				return code_vcs_gitpack_export_fail(
					"can not read target directory: " + target);
			}
			if (!names.empty())
			{
				return code_vcs_gitpack_export_fail(
					"target directory is not empty: " + target);
			}
		}
		if (vcs.refs.list_refs("refs/heads", heads) != 0)
		{
			return code_vcs_gitpack_export_fail("can not read .code refs/heads");
		}
		if (vcs.refs.list_refs("refs/tags", tags) != 0)
		{
			return code_vcs_gitpack_export_fail("can not read .code refs/tags");
		}
		code_vcs_gitpack_export_shorten_refs(heads, "refs/heads/");
		code_vcs_gitpack_export_shorten_refs(tags, "refs/tags/");
		if (heads.empty() && tags.empty())
		{
			return code_vcs_gitpack_export_fail("no refs to export");
		}
		if (vcs.refs.read_head(head_ref, head_sha) < 0)
		{
			return code_vcs_gitpack_export_fail("can not read .code/HEAD");
		}
		{
			static const char *heads_prefix = "refs/heads/";

			if (!ref_arg.empty())
			{
				std::string name = ref_arg;

				if (name.size() > strlen(heads_prefix) &&
					name.compare(0, strlen(heads_prefix), heads_prefix) == 0)
				{
					name = name.substr(strlen(heads_prefix));
				}
				if (heads.find(name) == heads.end())
				{
					return code_vcs_gitpack_export_fail("unknown ref: " + ref_arg);
				}
				default_branch = name;
			}
			else if (head_ref.size() > strlen(heads_prefix) &&
				head_ref.compare(0, strlen(heads_prefix), heads_prefix) == 0 &&
				heads.find(head_ref.substr(strlen(heads_prefix))) != heads.end())
			{
				default_branch = head_ref.substr(strlen(heads_prefix));
			}
			else if (heads.find("master") != heads.end())
			{
				default_branch = "master";
			}
			else if (!heads.empty())
			{
				default_branch = heads.begin()->first;
			}
		}
		//phase 1: translate every reachable object into memory (bottom up), so no .git byte is
		//written when the source repository is corrupt
		ctx.odb = &vcs.odb;
		ctx.deflater = &deflater;
		ctx.total_payload_bytes = 0;
		ctx.written = 0;
		for (lit = heads.begin(); lit != heads.end(); ++lit)
		{
			if (code_vcs_gitpack_export_object(ctx, lit->second, err) != 0)
			{
				return code_vcs_gitpack_export_fail(err);
			}
			if (ctx.objects[lit->second].type != (int)CODE_VCS_GITPACK_TYPE_COMMIT)
			{
				return code_vcs_gitpack_export_fail("branch " + lit->first +
					" does not point to a commit: " + lit->second);
			}
		}
		for (lit = tags.begin(); lit != tags.end(); ++lit)
		{
			if (code_vcs_gitpack_export_object(ctx, lit->second, err) != 0)
			{
				return code_vcs_gitpack_export_fail(err);
			}
		}
		if (!default_branch.empty())
		{
			head_commit_sha256 = heads[default_branch];
			head_sha1 = ctx.objects[head_commit_sha256].sha1;
		}
		else
		{
			//a tags-only history: .git/HEAD is detached at the first tag that peels to a commit
			for (lit = tags.begin(); lit != tags.end(); ++lit)
			{
				std::string peeled;

				if (vcs.refs.peel_tag(lit->second, peeled) != 0) continue;
				if (ctx.objects.find(peeled) == ctx.objects.end()) continue;
				if (ctx.objects[peeled].type != (int)CODE_VCS_GITPACK_TYPE_COMMIT)
				{
					continue;
				}
				head_commit_sha256 = peeled;
				head_sha1 = ctx.objects[head_commit_sha256].sha1;
				break;
			}
			if (head_sha1.empty())
			{
				return code_vcs_gitpack_export_fail(
					"no commit to export (refs/tags does not reach a commit)");
			}
		}
		//P128: flatten the exported HEAD tree once, before the first .git byte, so the DIRC
		//index and the optional work tree always describe the same validated file list
		if (code_vcs_gitpack_export_head_tree(ctx, head_commit_sha256, head_tree_sha256,
			err) != 0)
		{
			return code_vcs_gitpack_export_fail(err);
		}
		if (code_vcs_gitpack_export_collect_tree(ctx, head_tree_sha256, "", head_files, 0,
			err) != 0)
		{
			return code_vcs_gitpack_export_fail(err);
		}
		if (code_vcs_gitpack_export_sort_files(head_files, err) != 0)
		{
			return code_vcs_gitpack_export_fail(err);
		}
		if (worktree && code_vcs_gitpack_export_check_worktree(head_files, err) != 0)
		{
			return code_vcs_gitpack_export_fail(err);
		}
		//phase 2: write the standard git repository (<dir>/.git)
		git_dir = code_vcs_join(target, ".git");
		if (!code_vcs_dir_exists(target) && code_vcs_make_dirs(target) != 0)
		{
			return code_vcs_gitpack_export_fail(
				"can not create target directory: " + target);
		}
		for (it = ctx.objects.begin(); it != ctx.objects.end(); ++it)
		{
			if (code_vcs_gitpack_export_write_object(ctx, git_dir, it->first, err) != 0)
			{
				return code_vcs_gitpack_export_fail(err);
			}
		}
		//P128: a git repository is only recognized while <git-dir>/refs exists; a tags-only
		//--packed-refs export keeps no loose ref at all, so create the directory explicitly
		if (code_vcs_make_dirs(code_vcs_join(git_dir, "refs")) != 0)
		{
			return code_vcs_gitpack_export_fail(
				"can not create git refs directory: " + git_dir);
		}
		//P128: refs are either all loose (the P127 default) or packed: --packed-refs writes
		//the sorted packed-refs file and keeps only the HEAD branch loose, so the symbolic
		//.git/HEAD resolves through a real ref file under every git version
		if (packed_refs)
		{
			if (code_vcs_gitpack_export_write_packed_refs(ctx, git_dir, heads, tags,
				err) != 0)
			{
				return code_vcs_gitpack_export_fail(err);
			}
			if (!default_branch.empty())
			{
				std::string path = code_vcs_native_path(git_dir,
					"refs/heads/" + default_branch);
				std::string sha1 = ctx.objects[heads[default_branch]].sha1;

				if (code_vcs_gitpack_export_write_text(path, sha1 + "\n", err) != 0)
				{
					return code_vcs_gitpack_export_fail(err);
				}
			}
		}
		else
		{
			for (lit = heads.begin(); lit != heads.end(); ++lit)
			{
				std::string path = code_vcs_native_path(git_dir,
					"refs/heads/" + lit->first);
				std::string sha1 = ctx.objects[lit->second].sha1;

				if (code_vcs_gitpack_export_write_text(path, sha1 + "\n", err) != 0)
				{
					return code_vcs_gitpack_export_fail(err);
				}
			}
			for (lit = tags.begin(); lit != tags.end(); ++lit)
			{
				std::string path = code_vcs_native_path(git_dir,
					"refs/tags/" + lit->first);
				std::string sha1 = ctx.objects[lit->second].sha1;

				if (code_vcs_gitpack_export_write_text(path, sha1 + "\n", err) != 0)
				{
					return code_vcs_gitpack_export_fail(err);
				}
			}
		}
		{
			std::string head_text;

			if (!default_branch.empty())
			{
				head_text = "ref: refs/heads/" + default_branch + "\n";
			}
			else
			{
				head_text = head_sha1 + "\n";
			}
			if (code_vcs_gitpack_export_write_text(code_vcs_join(git_dir, "HEAD"),
				head_text, err) != 0)
			{
				return code_vcs_gitpack_export_fail(err);
			}
		}
		if (code_vcs_gitpack_export_write_text(code_vcs_join(git_dir, "config"),
			"[core]\n\trepositoryformatversion = 0\n\tfilemode = true\n"
			"\tbare = false\n", err) != 0)
		{
			return code_vcs_gitpack_export_fail(err);
		}
		//P128: --worktree materializes the exported HEAD commit tree as regular files and
		//the DIRC index is written last, so an existing index always describes the files
		//that are actually present
		//P144: the work tree files are stat'd while they are materialized; the zeroed stat
		//cache is used without --worktree (no work tree file exists) or with --no-stat
		real_stat = worktree && !no_stat;
		if (worktree && code_vcs_gitpack_export_write_worktree(ctx, vcs, target,
			head_files, real_stat, err) != 0)
		{
			return code_vcs_gitpack_export_fail(err);
		}
		if (code_vcs_gitpack_export_write_index(vcs, git_dir, head_files, err) != 0)
		{
			return code_vcs_gitpack_export_fail(err);
		}
		printf("vcs_export_git=ok objects=%llu refs=%llu head=%s index=1 worktree=%d "
			"packed_refs=%d stat=%s\n", ctx.written,
			(unsigned long long)(heads.size() + tags.size()), head_sha1.c_str(),
			worktree ? 1 : 0, packed_refs ? 1 : 0, real_stat ? "real" : "zero");
		return 0;
	}

	int Ccode_vcs_gitpack::my_init(void *p)
	{
		(void)p;
		this->name = "Ccode_vcs_gitpack";
		this->alias = "code_vcs_gitpack";
		this->cwd.clear();
		this->repo_root.clear();
		this->repo_dir.clear();
		return 0;
	}

	Ccode_vcs_gitpack::Ccode_vcs_gitpack()
	{
		this->my_init();
	}

	Ccode_vcs_gitpack::~Ccode_vcs_gitpack()
	{
	}
}

#ifndef CODE_VCS_GITPACK_TEST
#define CODE_VCS_GITPACK_TEST 0//1
#endif

#if CODE_VCS_GITPACK_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	return 0;
}
#endif
