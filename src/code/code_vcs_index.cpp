#include "code_vcs_index.h"
#include "code_vcs_submodule.h"//code_vcs_is_gitlink_oid: P148 text L1 gitlink mode

#include <algorithm>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if WINDOWS_OS
#include <fcntl.h>
#include <io.h>
#else
#include <sys/types.h>
#include <unistd.h>
#endif

namespace n_code_vcs {

//P144: the stat cache is zero by default, so a DIRC writer that is not given real work
//tree values still produces the P128 zeroed stat block byte for byte
code_vcs_index_stat::code_vcs_index_stat() : ctime_sec(0), ctime_nsec(0),
	mtime_sec(0), mtime_nsec(0), dev(0), ino(0), uid(0), gid(0), size(0)
{
}

code_vcs_index_entry::code_vcs_index_entry() : mode(0), stage(0)
{
}

//big endian readers of the on-disk index (git stores all integers big endian)
static unsigned int code_vcs_index_be16(const std::vector<unsigned char> &data, size_t pos)
{
	return ((unsigned int)data[pos] << 8) | (unsigned int)data[pos + 1];
}

static unsigned int code_vcs_index_be32(const std::vector<unsigned char> &data, size_t pos)
{
	return ((unsigned int)data[pos] << 24) | ((unsigned int)data[pos + 1] << 16) |
		((unsigned int)data[pos + 2] << 8) | (unsigned int)data[pos + 3];
}

static std::string code_vcs_index_hex(const unsigned char *data, size_t size)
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

static std::string code_vcs_index_count(unsigned long long value)
{
	char text[32];

	snprintf(text, sizeof(text), "%llu", value);
	return std::string(text);
}

//extension signature printed in error text; non printable bytes are masked
static std::string code_vcs_index_signature(const unsigned char *data, size_t size)
{
	std::string out;
	size_t i;

	out.resize(size);
	for (i = 0; i < size; ++i)
	{
		unsigned char c = data[i];
		out[i] = (c >= 0x20 && c < 0x7f) ? (char)c : '?';
	}
	return out;
}

//path rules: relative, '/' separated, no empty/"."/".." component, bounded, no NUL
static bool code_vcs_index_path_safe(const std::string &path)
{
	size_t i = 0;

	if (path.empty() || path.size() > CODE_VCS_INDEX_MAX_PATH) return false;
	if (path.find('\0') != std::string::npos) return false;
	while (i < path.size())
	{
		size_t end = path.find('/', i);
		std::string part;

		if (end == std::string::npos) end = path.size();
		part = path.substr(i, end - i);
		if (part.empty() || part == "." || part == "..") return false;
		i = end + 1;
	}
	return true;
}

static bool code_vcs_index_mode_valid(unsigned int mode)
{
	return mode == 0100644u || mode == 0100755u || mode == 0120000u || mode == 0160000u;
}

static bool code_vcs_index_oid_text(const std::string &text)
{
	size_t i;

	if (text.size() != 40 && text.size() != 64) return false;
	for (i = 0; i < text.size(); ++i)
	{
		if (!isxdigit((unsigned char)text[i])) return false;
	}
	return true;
}

//byte-wise path comparison (memcmp semantics, like git): signed char would sort
//high bytes differently from git on some platforms
static int code_vcs_index_path_compare(const std::string &a, const std::string &b)
{
	size_t size = a.size() < b.size() ? a.size() : b.size();
	size_t i;

	for (i = 0; i < size; ++i)
	{
		unsigned char ca = (unsigned char)a[i];
		unsigned char cb = (unsigned char)b[i];

		if (ca != cb) return ca < cb ? -1 : 1;
	}
	if (a.size() == b.size()) return 0;
	return a.size() < b.size() ? -1 : 1;
}

static bool code_vcs_index_entry_less(const code_vcs_index_entry &a,
	const code_vcs_index_entry &b)
{
	int cmp = code_vcs_index_path_compare(a.path, b.path);

	if (cmp != 0) return cmp < 0;
	return a.stage < b.stage;
}

// ---------------------------------------------------------------------------
// self contained SHA-1 and SHA-256: the index trailer is a hash of the whole
// file in front of it; no external crypto library is linked into this worker.
// ---------------------------------------------------------------------------

static unsigned int code_vcs_index_rotl(unsigned int x, unsigned int n)
{
	return (x << n) | (x >> (32 - n));
}

static unsigned int code_vcs_index_rotr(unsigned int x, unsigned int n)
{
	return (x >> n) | (x << (32 - n));
}

struct code_vcs_index_sha1_ctx
{
	unsigned int h[5];
	unsigned long long total;
	unsigned char buffer[64];
	size_t buffered;
};

static void code_vcs_index_sha1_init(code_vcs_index_sha1_ctx *ctx)
{
	ctx->h[0] = 0x67452301u;
	ctx->h[1] = 0xefcdab89u;
	ctx->h[2] = 0x98badcfeu;
	ctx->h[3] = 0x10325476u;
	ctx->h[4] = 0xc3d2e1f0u;
	ctx->total = 0;
	ctx->buffered = 0;
}

static void code_vcs_index_sha1_block(code_vcs_index_sha1_ctx *ctx,
	const unsigned char *block)
{
	unsigned int w[80];
	unsigned int a, b, c, d, e, f, k, temp;
	size_t i;

	for (i = 0; i < 16; ++i)
	{
		w[i] = ((unsigned int)block[i * 4] << 24) | ((unsigned int)block[i * 4 + 1] << 16) |
			((unsigned int)block[i * 4 + 2] << 8) | (unsigned int)block[i * 4 + 3];
	}
	for (i = 16; i < 80; ++i)
	{
		w[i] = code_vcs_index_rotl(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
	}
	a = ctx->h[0];
	b = ctx->h[1];
	c = ctx->h[2];
	d = ctx->h[3];
	e = ctx->h[4];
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
		temp = code_vcs_index_rotl(a, 5) + f + e + k + w[i];
		e = d;
		d = c;
		c = code_vcs_index_rotl(b, 30);
		b = a;
		a = temp;
	}
	ctx->h[0] += a;
	ctx->h[1] += b;
	ctx->h[2] += c;
	ctx->h[3] += d;
	ctx->h[4] += e;
}

static void code_vcs_index_sha1_update(code_vcs_index_sha1_ctx *ctx,
	const unsigned char *data, size_t size)
{
	size_t take;

	ctx->total += size;
	if (ctx->buffered)
	{
		take = 64 - ctx->buffered;
		if (take > size) take = size;
		memcpy(ctx->buffer + ctx->buffered, data, take);
		ctx->buffered += take;
		data += take;
		size -= take;
		if (ctx->buffered == 64)
		{
			code_vcs_index_sha1_block(ctx, ctx->buffer);
			ctx->buffered = 0;
		}
	}
	while (size >= 64)
	{
		code_vcs_index_sha1_block(ctx, data);
		data += 64;
		size -= 64;
	}
	if (size)
	{
		memcpy(ctx->buffer, data, size);
		ctx->buffered = size;
	}
}

static void code_vcs_index_sha1_final(code_vcs_index_sha1_ctx *ctx,
	unsigned char out[CODE_VCS_INDEX_SHA1_SIZE])
{
	unsigned long long bits = ctx->total * 8;
	unsigned char pad[72];
	size_t pad_len;
	size_t total_save = (size_t)ctx->total;
	size_t i;

	memset(pad, 0, sizeof(pad));
	pad[0] = 0x80;
	pad_len = (ctx->buffered < 56) ? (56 - ctx->buffered) : (120 - ctx->buffered);
	for (i = 0; i < 8; ++i) pad[pad_len + i] = (unsigned char)((bits >> (56 - 8 * i)) & 0xff);
	code_vcs_index_sha1_update(ctx, pad, pad_len + 8);
	ctx->total = (unsigned long long)total_save;
	for (i = 0; i < 5; ++i)
	{
		out[i * 4] = (unsigned char)((ctx->h[i] >> 24) & 0xff);
		out[i * 4 + 1] = (unsigned char)((ctx->h[i] >> 16) & 0xff);
		out[i * 4 + 2] = (unsigned char)((ctx->h[i] >> 8) & 0xff);
		out[i * 4 + 3] = (unsigned char)(ctx->h[i] & 0xff);
	}
}

static void code_vcs_index_sha1(const unsigned char *data, size_t size,
	unsigned char out[CODE_VCS_INDEX_SHA1_SIZE])
{
	code_vcs_index_sha1_ctx ctx;

	code_vcs_index_sha1_init(&ctx);
	code_vcs_index_sha1_update(&ctx, data, size);
	code_vcs_index_sha1_final(&ctx, out);
}

struct code_vcs_index_sha256_ctx
{
	unsigned int h[8];
	unsigned long long total;
	unsigned char buffer[64];
	size_t buffered;
};

static const unsigned int code_vcs_index_sha256_k[64] =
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

static void code_vcs_index_sha256_init(code_vcs_index_sha256_ctx *ctx)
{
	ctx->h[0] = 0x6a09e667u;
	ctx->h[1] = 0xbb67ae85u;
	ctx->h[2] = 0x3c6ef372u;
	ctx->h[3] = 0xa54ff53au;
	ctx->h[4] = 0x510e527fu;
	ctx->h[5] = 0x9b05688cu;
	ctx->h[6] = 0x1f83d9abu;
	ctx->h[7] = 0x5be0cd19u;
	ctx->total = 0;
	ctx->buffered = 0;
}

static void code_vcs_index_sha256_block(code_vcs_index_sha256_ctx *ctx,
	const unsigned char *block)
{
	unsigned int w[64];
	unsigned int a, b, c, d, e, f, g, h;
	size_t i;

	for (i = 0; i < 16; ++i)
	{
		w[i] = ((unsigned int)block[i * 4] << 24) | ((unsigned int)block[i * 4 + 1] << 16) |
			((unsigned int)block[i * 4 + 2] << 8) | (unsigned int)block[i * 4 + 3];
	}
	for (i = 16; i < 64; ++i)
	{
		unsigned int s0 = code_vcs_index_rotr(w[i - 15], 7) ^
			code_vcs_index_rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
		unsigned int s1 = code_vcs_index_rotr(w[i - 2], 17) ^
			code_vcs_index_rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);

		w[i] = w[i - 16] + s0 + w[i - 7] + s1;
	}
	a = ctx->h[0];
	b = ctx->h[1];
	c = ctx->h[2];
	d = ctx->h[3];
	e = ctx->h[4];
	f = ctx->h[5];
	g = ctx->h[6];
	h = ctx->h[7];
	for (i = 0; i < 64; ++i)
	{
		unsigned int s1 = code_vcs_index_rotr(e, 6) ^ code_vcs_index_rotr(e, 11) ^
			code_vcs_index_rotr(e, 25);
		unsigned int ch = (e & f) ^ ((~e) & g);
		unsigned int t1 = h + s1 + ch + code_vcs_index_sha256_k[i] + w[i];
		unsigned int s0 = code_vcs_index_rotr(a, 2) ^ code_vcs_index_rotr(a, 13) ^
			code_vcs_index_rotr(a, 22);
		unsigned int maj = (a & b) ^ (a & c) ^ (b & c);
		unsigned int t2 = s0 + maj;

		h = g;
		g = f;
		f = e;
		e = d + t1;
		d = c;
		c = b;
		b = a;
		a = t1 + t2;
	}
	ctx->h[0] += a;
	ctx->h[1] += b;
	ctx->h[2] += c;
	ctx->h[3] += d;
	ctx->h[4] += e;
	ctx->h[5] += f;
	ctx->h[6] += g;
	ctx->h[7] += h;
}

static void code_vcs_index_sha256_update(code_vcs_index_sha256_ctx *ctx,
	const unsigned char *data, size_t size)
{
	size_t take;

	ctx->total += size;
	if (ctx->buffered)
	{
		take = 64 - ctx->buffered;
		if (take > size) take = size;
		memcpy(ctx->buffer + ctx->buffered, data, take);
		ctx->buffered += take;
		data += take;
		size -= take;
		if (ctx->buffered == 64)
		{
			code_vcs_index_sha256_block(ctx, ctx->buffer);
			ctx->buffered = 0;
		}
	}
	while (size >= 64)
	{
		code_vcs_index_sha256_block(ctx, data);
		data += 64;
		size -= 64;
	}
	if (size)
	{
		memcpy(ctx->buffer, data, size);
		ctx->buffered = size;
	}
}

static void code_vcs_index_sha256_final(code_vcs_index_sha256_ctx *ctx,
	unsigned char out[CODE_VCS_INDEX_SHA256_SIZE])
{
	unsigned long long bits = ctx->total * 8;
	unsigned char pad[72];
	size_t pad_len;
	size_t total_save = (size_t)ctx->total;
	size_t i;

	memset(pad, 0, sizeof(pad));
	pad[0] = 0x80;
	pad_len = (ctx->buffered < 56) ? (56 - ctx->buffered) : (120 - ctx->buffered);
	for (i = 0; i < 8; ++i) pad[pad_len + i] = (unsigned char)((bits >> (56 - 8 * i)) & 0xff);
	code_vcs_index_sha256_update(ctx, pad, pad_len + 8);
	ctx->total = (unsigned long long)total_save;
	for (i = 0; i < 8; ++i)
	{
		out[i * 4] = (unsigned char)((ctx->h[i] >> 24) & 0xff);
		out[i * 4 + 1] = (unsigned char)((ctx->h[i] >> 16) & 0xff);
		out[i * 4 + 2] = (unsigned char)((ctx->h[i] >> 8) & 0xff);
		out[i * 4 + 3] = (unsigned char)(ctx->h[i] & 0xff);
	}
}

static void code_vcs_index_sha256(const unsigned char *data, size_t size,
	unsigned char out[CODE_VCS_INDEX_SHA256_SIZE])
{
	code_vcs_index_sha256_ctx ctx;

	code_vcs_index_sha256_init(&ctx);
	code_vcs_index_sha256_update(&ctx, data, size);
	code_vcs_index_sha256_final(&ctx, out);
}

//true when data[0..trailer) hashes to the hash_size byte trailer at data[trailer..]
static bool code_vcs_index_hash_matches(const std::vector<unsigned char> &data,
	size_t trailer, size_t hash_size)
{
	const unsigned char *bytes = data.empty() ? nullptr : &data[0];
	unsigned char digest[CODE_VCS_INDEX_SHA256_SIZE];

	if (hash_size == CODE_VCS_INDEX_SHA1_SIZE)
	{
		code_vcs_index_sha1(bytes, trailer, digest);
		return trailer + CODE_VCS_INDEX_SHA1_SIZE == data.size() &&
			memcmp(digest, &data[trailer], CODE_VCS_INDEX_SHA1_SIZE) == 0;
	}
	code_vcs_index_sha256(bytes, trailer, digest);
	return trailer + CODE_VCS_INDEX_SHA256_SIZE == data.size() &&
		memcmp(digest, &data[trailer], CODE_VCS_INDEX_SHA256_SIZE) == 0;
}

//one parse attempt: entries, extension area and the trailer offset; error is
//empty on success and carries the human readable detail on failure (no output)
struct code_vcs_index_parse
{
	std::vector<code_vcs_index_entry> entries;
	size_t trailer;
};

static int code_vcs_index_parse_layout(const std::vector<unsigned char> &data,
	size_t oid_size, code_vcs_index_parse &out, std::string &error)
{
	size_t total = data.size();
	size_t fixed = CODE_VCS_INDEX_STAT + oid_size + CODE_VCS_INDEX_FLAGS;
	size_t pos = CODE_VCS_INDEX_HEADER;
	size_t count;
	unsigned int version;
	size_t i;

	out.entries.clear();
	out.trailer = 0;
	error.clear();
	if (total < CODE_VCS_INDEX_HEADER + oid_size)
	{
		error = "file is too small: " + code_vcs_index_count(total) + " bytes";
		return 1;
	}
	out.trailer = total - oid_size;
	version = code_vcs_index_be32(data, 4);
	count = (size_t)code_vcs_index_be32(data, 8);
	if (count > (out.trailer - CODE_VCS_INDEX_HEADER) / (fixed + 2))
	{
		error = "entry count " + code_vcs_index_count(count) + " does not fit the file";
		return 1;
	}
	for (i = 0; i < count; ++i)
	{
		code_vcs_index_entry entry;
		size_t entry_start = pos;
		size_t needed = fixed;
		size_t path_start;
		size_t scan;
		size_t path_len;
		size_t entry_len;
		size_t pad;
		size_t k;
		unsigned int mode;
		unsigned int flags;
		unsigned int name_len;
		unsigned int stage;
		std::string number = code_vcs_index_count((unsigned long long)(i + 1));

		if (pos + needed > out.trailer)
		{
			error = "truncated entry " + number;
			return 1;
		}
		mode = code_vcs_index_be32(data, pos + 24);
		flags = code_vcs_index_be16(data, pos + CODE_VCS_INDEX_STAT + oid_size);
		name_len = flags & CODE_VCS_INDEX_NAME_MASK;
		stage = (flags >> 12) & 3u;
		if (version >= 3 && (flags & CODE_VCS_INDEX_FLAG_EXTENDED) != 0)
		{
			needed += CODE_VCS_INDEX_EXT_FLAGS;
			if (pos + needed > out.trailer)
			{
				error = "truncated extended flags in entry " + number;
				return 1;
			}
		}
		path_start = entry_start + needed;
		scan = path_start;
		while (scan < out.trailer && data[scan] != 0) ++scan;
		if (scan >= out.trailer)
		{
			error = "entry " + number + " path is not NUL-terminated";
			return 1;
		}
		path_len = scan - path_start;
		if (path_len == 0)
		{
			error = "entry " + number + " has an empty path";
			return 1;
		}
		if (path_len > CODE_VCS_INDEX_MAX_PATH)
		{
			error = "entry " + number + " path is too long";
			return 1;
		}
		if (name_len != CODE_VCS_INDEX_NAME_MASK && (size_t)name_len != path_len)
		{
			error = "entry " + number + " name length mismatch";
			return 1;
		}
		if (mode == 040000u)
		{
			error = "entry " + number + " is a sparse directory (not supported)";
			return 1;
		}
		if (!code_vcs_index_mode_valid(mode))
		{
			char mode_text[32];

			snprintf(mode_text, sizeof(mode_text), "%o", mode);
			error = "entry " + number + " has an unknown file mode: " + mode_text;
			return 1;
		}
		entry.path.assign((const char *)&data[path_start], path_len);
		if (!code_vcs_index_path_safe(entry.path))
		{
			error = "entry " + number + " path escapes the repository: " + entry.path;
			return 1;
		}
		entry.oid = code_vcs_index_hex(&data[entry_start + CODE_VCS_INDEX_STAT], oid_size);
		entry.mode = mode;
		entry.stage = stage;
		entry_len = needed + path_len + 1;
		pad = (CODE_VCS_INDEX_ALIGN - (entry_len % CODE_VCS_INDEX_ALIGN)) % CODE_VCS_INDEX_ALIGN;
		if (entry_start + entry_len + pad > out.trailer)
		{
			error = "truncated entry " + number + " padding";
			return 1;
		}
		for (k = 0; k < pad; ++k)
		{
			if (data[entry_start + entry_len + k] != 0)
			{
				error = "entry " + number + " padding is not NUL";
				return 1;
			}
		}
		out.entries.push_back(entry);
		pos = entry_start + entry_len + pad;
	}
	//optional extensions: "<signature><u32 be size><payload>"; a lowercase
	//signature marks a required extension this reader does not understand
	while (pos < out.trailer)
	{
		unsigned int ext_size;
		std::string signature;

		if (out.trailer - pos < 8)
		{
			error = "truncated extension header";
			return 1;
		}
		ext_size = code_vcs_index_be32(data, pos + 4);
		signature = code_vcs_index_signature(&data[pos], 4);
		if ((unsigned long long)ext_size > (unsigned long long)(out.trailer - pos - 8))
		{
			error = "truncated extension: " + signature;
			return 1;
		}
		if (data[pos] >= 'a' && data[pos] <= 'z')
		{
			error = "unsupported required extension: " + signature;
			return 1;
		}
		pos += 8 + (size_t)ext_size;
	}
	std::sort(out.entries.begin(), out.entries.end(), code_vcs_index_entry_less);
	return 0;
}

//detect the text L1 layout: first non empty line is "<40|64 hex> <path>"
static bool code_vcs_index_text_candidate(const std::vector<unsigned char> &data)
{
	size_t pos = 0;

	if (data.empty()) return true;
	if (memchr(&data[0], 0, data.size()) != nullptr) return false;
	while (pos < data.size())
	{
		size_t end = pos;
		std::string line;
		size_t space;

		while (end < data.size() && data[end] != '\n') ++end;
		line.assign((const char *)&data[pos], end - pos);
		pos = (end < data.size()) ? end + 1 : data.size();
		if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
		if (line.empty()) continue;
		space = line.find(' ');
		if (space == std::string::npos || space == 0 || space + 1 >= line.size()) return false;
		return code_vcs_index_oid_text(line.substr(0, space));
	}
	return true;
}

//true when the path names the native text L1 index (<repo>/.code/index); an empty
//file is only accepted as the empty text index there, never as a git index
static bool code_vcs_index_native_path(const std::string &path)
{
	std::string normalized = path;

#if WINDOWS_OS
	normalized = code_vcs_lower(normalized);
	{
		size_t i;

		for (i = 0; i < normalized.size(); ++i)
		{
			if (normalized[i] == '/') normalized[i] = '\\';
		}
	}
	if (normalized.size() < 12) return false;
	return normalized.compare(normalized.size() - 12, 12, "\\.code\\index") == 0;
#else
	if (normalized.size() < 12) return false;
	return normalized.compare(normalized.size() - 12, 12, "/.code/index") == 0;
#endif
}

static int code_vcs_index_stream_size(FILE *fp, unsigned long long &size)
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

int Ccode_vcs_index::my_init(void *p)
{
	(void)p;
	this->name = "Ccode_vcs_index";
	this->alias = "code_vcs_index";
	this->cwd.clear();
	this->repo_root.clear();
	this->repo_dir.clear();
	return 0;
}

Ccode_vcs_index::Ccode_vcs_index()
{
	this->my_init();
}

Ccode_vcs_index::~Ccode_vcs_index()
{
}

//first existing candidate: <repo_root>/.git/index wins over <repo_root>/.code/index
std::string Ccode_vcs_index::default_index_path()
{
	std::string git;
	std::string code;

	if (this->repo_root.empty()) return std::string();
	git = code_vcs_join(code_vcs_join(this->repo_root, ".git"), "index");
	if (code_vcs_file_exists(git)) return git;
	code = code_vcs_join(code_vcs_join(this->repo_root, ".code"), "index");
	if (code_vcs_file_exists(code)) return code;
	return std::string();
}

int Ccode_vcs_index::read_file(const std::string &path, std::vector<unsigned char> &data,
	size_t max_size)
{
	FILE *fp;
	unsigned long long size = 0;
	size_t got = 0;
	int ret = 0;

	data.clear();
	if (path.empty() || path.size() > CODE_VCS_INDEX_MAX_PATH) return -1;
	fp = fopen(path.c_str(), "rb");
	if (!fp) return -1;
	if (code_vcs_index_stream_size(fp, size) != 0)
	{
		fclose(fp);
		return -1;
	}
	if (size > (unsigned long long)max_size)
	{
		fclose(fp);
		return 1;
	}
	data.assign((size_t)size, 0);
	while (got < data.size())
	{
		size_t n = fread(&data[got], 1, data.size() - got, fp);

		if (n == 0)
		{
			ret = -1;
			break;
		}
		got += n;
	}
	if (ret == 0 && ferror(fp)) ret = -1;
	if (fclose(fp) != 0 && ret == 0) ret = -1;
	if (ret != 0) data.clear();
	return ret;
}

//parse a "DIRC" buffer: object name width is not declared in the header, so try
//sha256 (32 byte oid + sha256 trailer) first and fall back to sha1 (20 + 20)
int Ccode_vcs_index::read_binary_index(const std::vector<unsigned char> &data,
	std::vector<code_vcs_index_entry> &entries)
{
	size_t widths[2];
	code_vcs_index_parse parses[2];
	std::string errors[2];
	int parsed[2];
	unsigned int version;
	size_t i;
	std::string detail;

	entries.clear();
	if (data.size() < CODE_VCS_INDEX_HEADER + CODE_VCS_INDEX_SHA1_SIZE)
	{
		code_vcs_error("invalid index: file is too small: " +
			code_vcs_index_count(data.size()) + " bytes");
		return 1;
	}
	if (data[0] != 'D' || data[1] != 'I' || data[2] != 'R' || data[3] != 'C')
	{
		code_vcs_error("invalid index: bad magic: not DIRC");
		return 1;
	}
	version = code_vcs_index_be32(data, 4);
	if (version == 4)
	{
		code_vcs_error("invalid index: unsupported index version: 4 (prefix compression)");
		return 1;
	}
	if (version != 2 && version != 3)
	{
		code_vcs_error("invalid index: unsupported index version: " +
			code_vcs_index_count(version));
		return 1;
	}
	widths[0] = CODE_VCS_INDEX_SHA256_SIZE;
	widths[1] = CODE_VCS_INDEX_SHA1_SIZE;
	for (i = 0; i < 2; ++i)
	{
		parsed[i] = code_vcs_index_parse_layout(data, widths[i], parses[i], errors[i]);
		if (parsed[i] == 0 && code_vcs_index_hash_matches(data, parses[i].trailer, widths[i]))
		{
			entries.swap(parses[i].entries);
			return 0;
		}
	}
	if (parsed[0] == 0 && parsed[1] == 0)
	{
		detail = "checksum mismatch: sha256 and sha1 trailers do not match";
	}
	else if (parsed[0] == 0)
	{
		detail = "checksum mismatch: sha256 trailer does not match";
	}
	else if (parsed[1] == 0)
	{
		detail = "checksum mismatch: sha1 trailer does not match";
	}
	else
	{
		detail = errors[1];//sha1 is the baseline git index width
	}
	code_vcs_error("invalid index: " + detail);
	return 1;
}

//parse the native text L1 index: one "<sha> <path>" line per entry. P148: a line whose
//object name is the P146 zero padded git SHA-1 placeholder is a mode 0160000 gitlink (a
//checkout leaves that line in the text index, the flat .code model has no other mode word),
//so ls-files --stage and the status/tree readers report the same mode as a DIRC entry
int Ccode_vcs_index::read_text_index(const std::vector<unsigned char> &data,
	std::vector<code_vcs_index_entry> &entries)
{
	size_t pos = 0;
	unsigned long long line_no = 0;

	entries.clear();
	while (pos < data.size())
	{
		size_t end = pos;
		std::string line;
		std::string number;
		size_t space;
		code_vcs_index_entry entry;

		while (end < data.size() && data[end] != '\n') ++end;
		line.assign((const char *)&data[pos], end - pos);
		pos = (end < data.size()) ? end + 1 : data.size();
		++line_no;
		if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
		if (line.empty()) continue;
		number = code_vcs_index_count(line_no);
		space = line.find(' ');
		if (space == std::string::npos || space == 0 || space + 1 >= line.size())
		{
			code_vcs_error("invalid index: text line " + number + ": expected \"<oid> <path>\"");
			return 1;
		}
		entry.oid = code_vcs_lower(line.substr(0, space));
		if (!code_vcs_index_oid_text(entry.oid))
		{
			code_vcs_error("invalid index: text line " + number +
				": invalid object name: " + line.substr(0, space));
			return 1;
		}
		entry.path = line.substr(space + 1);
		if (!code_vcs_index_path_safe(entry.path))
		{
			code_vcs_error("invalid index: text line " + number +
				": path escapes the repository: " + entry.path);
			return 1;
		}
		//P148: the text L1 index has no mode word; only the P146 placeholder object name
		//marks a gitlink, every other line stays an ordinary 0100644 blob
		entry.mode = code_vcs_is_gitlink_oid(entry.oid) ? 0160000u : 0100644u;
		entry.stage = 0;
		entries.push_back(entry);
	}
	std::sort(entries.begin(), entries.end(), code_vcs_index_entry_less);
	return 0;
}

//read one index file: a "DIRC" buffer is binary git, anything else has to be
//the text L1 layout (so a repository that still has the native index works)
int Ccode_vcs_index::read_index(const std::string &path,
	std::vector<code_vcs_index_entry> &entries, std::string &source)
{
	std::vector<unsigned char> data;
	int ret;

	entries.clear();
	source.clear();
	if (path.empty())
	{
		code_vcs_error("invalid index: empty index path");
		return 1;
	}
	ret = this->read_file(path, data, CODE_VCS_INDEX_MAX_FILE);
	if (ret == 1)
	{
		code_vcs_error("invalid index: file too large (max 256 MiB): " + path);
		return 1;
	}
	if (ret != 0)
	{
		code_vcs_error("invalid index: can not read file: " + path);
		return 1;
	}
	if (data.empty())
	{
		if (!code_vcs_index_native_path(path))
		{
			code_vcs_error("invalid index: file is too small: 0 bytes");
			return 1;
		}
		source = "text";//empty native .code/index: a valid empty text L1 index
		return 0;
	}
	if (data.size() >= 4 && data[0] == 'D' && data[1] == 'I' && data[2] == 'R' &&
		data[3] == 'C')
	{
		if (this->read_binary_index(data, entries) != 0) return 1;
		source = "git";
		return 0;
	}
	if (!code_vcs_index_text_candidate(data))
	{
		code_vcs_error("invalid index: bad magic: not DIRC (and not a text L1 index)");
		return 1;
	}
	if (this->read_text_index(data, entries) != 0) return 1;
	source = "text";
	return 0;
}

static void code_vcs_index_put_be16(std::vector<unsigned char> &data, unsigned int value)
{
	data.push_back((unsigned char)((value >> 8) & 0xff));
	data.push_back((unsigned char)(value & 0xff));
}

static void code_vcs_index_put_be32(std::vector<unsigned char> &data, unsigned int value)
{
	data.push_back((unsigned char)((value >> 24) & 0xff));
	data.push_back((unsigned char)((value >> 16) & 0xff));
	data.push_back((unsigned char)((value >> 8) & 0xff));
	data.push_back((unsigned char)(value & 0xff));
}

//serialize a git "DIRC" version 2 index: header, entries sorted by (path, stage),
//the stat cache words from entry.stat with the mode word in its fixed slot, then the
//trailing object-name checksum. The default zeroed stat cache keeps the P128 bytes;
//real values come from a materialized work tree file (P144 export-git --worktree).
//The object name width follows the first entry (40 hex => sha1/20 bytes, 64 hex =>
//sha256/32 bytes), so the same writer serves both repository widths.
int Ccode_vcs_index::build_binary_index(const std::vector<code_vcs_index_entry> &entries,
	std::vector<unsigned char> &data)
{
	std::vector<code_vcs_index_entry> sorted = entries;
	size_t oid_size = CODE_VCS_INDEX_SHA256_SIZE;
	size_t i;
	unsigned char digest[CODE_VCS_INDEX_SHA256_SIZE];

	data.clear();
	std::sort(sorted.begin(), sorted.end(), code_vcs_index_entry_less);
	if (!sorted.empty())
	{
		size_t oid_text = sorted[0].oid.size();

		if (oid_text == CODE_VCS_INDEX_SHA1_SIZE * 2) oid_size = CODE_VCS_INDEX_SHA1_SIZE;
		else if (oid_text == CODE_VCS_INDEX_SHA256_SIZE * 2) oid_size = CODE_VCS_INDEX_SHA256_SIZE;
		else
		{
			code_vcs_error("invalid index: invalid object name width: " +
				code_vcs_index_count(oid_text));
			return 1;
		}
	}
	for (i = 0; i < sorted.size(); ++i)
	{
		const code_vcs_index_entry &entry = sorted[i];

		if (entry.oid.size() != oid_size * 2 || !code_vcs_index_oid_text(entry.oid))
		{
			code_vcs_error("invalid index: invalid object name: " + entry.oid);
			return 1;
		}
		if (!code_vcs_index_mode_valid(entry.mode))
		{
			char mode_text[32];

			snprintf(mode_text, sizeof(mode_text), "%o", entry.mode);
			code_vcs_error("invalid index: unknown file mode: " + std::string(mode_text));
			return 1;
		}
		if (entry.stage > 3)
		{
			code_vcs_error("invalid index: invalid merge stage: " +
				code_vcs_index_count(entry.stage));
			return 1;
		}
		if (!code_vcs_index_path_safe(entry.path))
		{
			code_vcs_error("invalid index: path escapes the repository: " + entry.path);
			return 1;
		}
	}
	data.push_back((unsigned char)'D');
	data.push_back((unsigned char)'I');
	data.push_back((unsigned char)'R');
	data.push_back((unsigned char)'C');
	code_vcs_index_put_be32(data, 2);//version 2: no extended flags
	code_vcs_index_put_be32(data, (unsigned int)sorted.size());
	for (i = 0; i < sorted.size(); ++i)
	{
		const code_vcs_index_entry &entry = sorted[i];
		std::vector<unsigned char> raw;
		unsigned int name_len;
		size_t entry_start = data.size();
		size_t entry_len;
		size_t pad;
		size_t k;

		//stat cache: ten big endian u32 words; mode is the seventh (offset 24), the
		//other nine words come from entry.stat (all zero unless a real work tree stat
		//was recorded, so the legacy output stays byte identical)
		code_vcs_index_put_be32(data, entry.stat.ctime_sec);
		code_vcs_index_put_be32(data, entry.stat.ctime_nsec);
		code_vcs_index_put_be32(data, entry.stat.mtime_sec);
		code_vcs_index_put_be32(data, entry.stat.mtime_nsec);
		code_vcs_index_put_be32(data, entry.stat.dev);
		code_vcs_index_put_be32(data, entry.stat.ino);
		code_vcs_index_put_be32(data, entry.mode);
		code_vcs_index_put_be32(data, entry.stat.uid);
		code_vcs_index_put_be32(data, entry.stat.gid);
		code_vcs_index_put_be32(data, entry.stat.size);
		if (!code_vcs_hex_to_bytes(entry.oid, raw) || raw.size() != oid_size)
		{
			code_vcs_error("invalid index: invalid object name: " + entry.oid);
			return 1;
		}
		data.insert(data.end(), raw.begin(), raw.end());
		name_len = entry.path.size() < CODE_VCS_INDEX_NAME_MASK ?
			(unsigned int)entry.path.size() : CODE_VCS_INDEX_NAME_MASK;
		code_vcs_index_put_be16(data, name_len | ((unsigned int)entry.stage << 12));
		data.insert(data.end(), entry.path.begin(), entry.path.end());
		data.push_back(0);//NUL terminated path
		entry_len = data.size() - entry_start;
		pad = (CODE_VCS_INDEX_ALIGN - (entry_len % CODE_VCS_INDEX_ALIGN)) % CODE_VCS_INDEX_ALIGN;
		for (k = 0; k < pad; ++k) data.push_back(0);
	}
	if (data.size() > CODE_VCS_INDEX_MAX_FILE)
	{
		code_vcs_error("invalid index: serialized index too large (max 256 MiB)");
		data.clear();
		return 1;
	}
	if (oid_size == CODE_VCS_INDEX_SHA1_SIZE)
	{
		code_vcs_index_sha1(data.empty() ? nullptr : &data[0], data.size(), digest);
		data.insert(data.end(), digest, digest + CODE_VCS_INDEX_SHA1_SIZE);
	}
	else
	{
		code_vcs_index_sha256(data.empty() ? nullptr : &data[0], data.size(), digest);
		data.insert(data.end(), digest, digest + CODE_VCS_INDEX_SHA256_SIZE);
	}
	return 0;
}

//write a binary DIRC version 2 index through the same exclusive ".lock" + rename
//path as the ref files, so a failed write keeps the previous index file intact
int Ccode_vcs_index::save_binary_index(const std::string &path,
	const std::vector<code_vcs_index_entry> &entries)
{
	std::vector<unsigned char> data;
	std::string bytes;

	if (path.empty())
	{
		code_vcs_error("invalid index: empty index path");
		return 1;
	}
	if (path.size() > CODE_VCS_INDEX_MAX_PATH)
	{
		code_vcs_error("invalid index: index path too long");
		return 1;
	}
	if (this->build_binary_index(entries, data) != 0) return 1;
	bytes.assign((const char *)&data[0], data.size());
	return code_vcs_write_file_locked(path, bytes);
}

}

#ifndef CODE_VCS_INDEX_TEST
#define CODE_VCS_INDEX_TEST 0//1
#endif

#if CODE_VCS_INDEX_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	return 0;
}
#endif
