#include "code_vcs_pack.h"
#include "code_vcs.h"

#include <algorithm>
#include <map>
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

//Ccode_vcs_pack (P121/P123/P124): self-developed pack container of the vcs engine.
//The byte layout is documented in code_vcs_pack.h; every multi byte integer is written and
//read as explicit little endian, a version 3 payload is one real zlib stream (RFC1950 wrapper
//around an RFC1951 deflate stream with stored, fixed Huffman or dynamic Huffman blocks; the
//writer compresses with fixed Huffman plus LZ77 and falls back to stored blocks when that is
//smaller) and the object identity stays the repository SHA-256 oid.
//loose objects remain the primary store: Ccode_vcs_odb::read_object/has_object try the loose
//file first and only then call the read side declared in this header
//(code_vcs_pack_read_object/code_vcs_pack_has_object).
//P136 exposes code_vcs_pack_merge_repo: the same verified decode + version 3 writer as
//"pack"/"repack", but over an explicit repository directory instead of the command object's
//published repo state. The remote push transport calls it on the remote .code after writing
//the pushed objects and refs, so a remote that already owns objects.pack keeps one cumulative
//pack and does not regrow a loose object tree; a directory without a pack pair is left
//untouched (push never creates a remote pack) and a corrupt pair fails before anything is
//written.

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

	static void code_vcs_pack_put_u32_be(unsigned char *p, unsigned int value)
	{
		p[0] = (unsigned char)((value >> 24) & 0xffu);
		p[1] = (unsigned char)((value >> 16) & 0xffu);
		p[2] = (unsigned char)((value >> 8) & 0xffu);
		p[3] = (unsigned char)(value & 0xffu);
	}

	static unsigned int code_vcs_pack_get_u32_be(const unsigned char *p)
	{
		return ((unsigned int)p[0] << 24) | ((unsigned int)p[1] << 16) |
			((unsigned int)p[2] << 8) | (unsigned int)p[3];
	}

	//------------------------------------------------------------------------------
	//zlib frames (P123/P124)
	//
	//version 2 (P123): every record payload is one complete zlib stream that uses stored
	//(uncompressed) deflate blocks only. The frame length is a pure function of the original
	//payload length P, which keeps the record area walk-able and lets verify derive and check
	//the stored size: 78 01 + blocks * 5 + P + 4, blocks = P == 0 ? 1 : ceil(P / 65535).
	//The writer emitted the canonical split (a full 65535 byte block until the last one), so
	//the v2 reader still rejects a non canonical or truncated stream instead of trusting
	//LEN/NLEN; v2 packs are read only now (writers emit v3).
	//version 3 (P124): a record payload is one real zlib stream. The writer compresses with
	//RFC1951 fixed Huffman codes and a greedy LZ77 matcher (3..258 byte matches, 32 KiB
	//window) and keeps the canonical stored-block frame when that is smaller (random data
	//does not grow). The reader (inflate) accepts stored (BTYPE=00), fixed (BTYPE=01) and
	//dynamic (BTYPE=10) Huffman blocks, so a payload compressed by zlib/git decompresses
	//unchanged. Both decoding paths validate the zlib header, the adler32 trailer, the exact
	//decoded length P and the exact frame length (a truncated, padded or corrupt stream is
	//reported, never silently accepted).
	//------------------------------------------------------------------------------

	static unsigned int code_vcs_pack_adler32(const unsigned char *data, size_t size)
	{
		unsigned int a = 1;
		unsigned int b = 0;
		size_t i;

		for (i = 0; i < size; ++i)
		{
			a += (unsigned int)data[i];
			if (a >= 65521u) a -= 65521u;
			b += a;
			if (b >= 65521u) b -= 65521u;
		}
		return (b << 16) | a;
	}

	//stored frame length of one version 2 record payload (0 ok / 1 payload too large)
	static int code_vcs_pack_zlib_stored_size(unsigned long long payload_size,
		unsigned long long &stored_size)
	{
		unsigned long long blocks;

		stored_size = 0;
		if (payload_size > (unsigned long long)CODE_VCS_MAX_FILE) return 1;
		blocks = payload_size == 0 ? 1 : (payload_size + 65534) / 65535;
		stored_size = 2 + blocks * 5 + payload_size + 4;
		return 0;
	}

	static int code_vcs_pack_zlib_stored_encode(const std::vector<unsigned char> &payload,
		std::vector<unsigned char> &frame)
	{
		unsigned long long stored = 0;
		unsigned int adler;
		size_t blocks;
		size_t block;
		size_t pos = 0;

		frame.clear();
		if (code_vcs_pack_zlib_stored_size((unsigned long long)payload.size(), stored) != 0)
		{
			return 1;
		}
		blocks = payload.empty() ? 1 :
			(payload.size() + (size_t)CODE_VCS_PACK_ZLIB_BLOCK_MAX - 1) /
			(size_t)CODE_VCS_PACK_ZLIB_BLOCK_MAX;
		frame.reserve((size_t)stored);
		frame.push_back((unsigned char)CODE_VCS_PACK_ZLIB_CMF);
		frame.push_back((unsigned char)CODE_VCS_PACK_ZLIB_FLG);
		for (block = 0; block < blocks; ++block)
		{
			size_t len = payload.size() - pos;
			unsigned int nlen;

			if (len > (size_t)CODE_VCS_PACK_ZLIB_BLOCK_MAX)
			{
				len = (size_t)CODE_VCS_PACK_ZLIB_BLOCK_MAX;
			}
			nlen = (~(unsigned int)len) & 0xffffu;
			frame.push_back(block + 1 == blocks ? (unsigned char)0x01 : (unsigned char)0x00);
			frame.push_back((unsigned char)(len & 0xffu));
			frame.push_back((unsigned char)((len >> 8) & 0xffu));
			frame.push_back((unsigned char)(nlen & 0xffu));
			frame.push_back((unsigned char)((nlen >> 8) & 0xffu));
			if (len > 0)
			{
				frame.insert(frame.end(), payload.begin() + pos, payload.begin() + (pos + len));
			}
			pos += len;
		}
		adler = code_vcs_pack_adler32(payload.empty() ? nullptr : &payload[0],
			payload.size());
		frame.insert(frame.end(), (size_t)CODE_VCS_PACK_ZLIB_ADLER, 0);
		code_vcs_pack_put_u32_be(&frame[frame.size() - CODE_VCS_PACK_ZLIB_ADLER], adler);
		return 0;
	}

	//decode/validate one version 2 stored-block frame against the original payload length;
	//canonical block split, LEN/NLEN complement, exact frame size, decoded length and adler32
	//are all checked, so a corrupted compressed stream is reported instead of a wrong payload
	static int code_vcs_pack_zlib_stored_decode(const std::vector<unsigned char> &frame,
		unsigned long long payload_size, std::vector<unsigned char> &payload,
		std::string &err)
	{
		unsigned long long stored = 0;
		unsigned int want_adler;
		unsigned int got_adler;
		size_t blocks;
		size_t block;
		size_t pos = 2;

		payload.clear();
		err.clear();
		if (code_vcs_pack_zlib_stored_size(payload_size, stored) != 0)
		{
			err = "object payload too large";
			return 1;
		}
		if (frame.size() != (size_t)stored)
		{
			err = "zlib stored frame size mismatch";
			return 1;
		}
		if (frame.size() < 6 ||
			frame[0] != (unsigned char)CODE_VCS_PACK_ZLIB_CMF ||
			frame[1] != (unsigned char)CODE_VCS_PACK_ZLIB_FLG)
		{
			err = "invalid zlib header";
			return 1;
		}
		blocks = payload_size == 0 ? 1 :
			((size_t)payload_size + (size_t)CODE_VCS_PACK_ZLIB_BLOCK_MAX - 1) /
			(size_t)CODE_VCS_PACK_ZLIB_BLOCK_MAX;
		payload.reserve((size_t)payload_size);
		for (block = 0; block < blocks; ++block)
		{
			unsigned long long left = payload_size - (unsigned long long)payload.size();
			size_t want = left > (unsigned long long)CODE_VCS_PACK_ZLIB_BLOCK_MAX ?
				(size_t)CODE_VCS_PACK_ZLIB_BLOCK_MAX : (size_t)left;
			unsigned int len;
			unsigned int nlen;

			if (pos + 5 > frame.size())
			{
				err = "truncated zlib stored block";
				return 1;
			}
			if (frame[pos] != (block + 1 == blocks ? (unsigned char)0x01 : (unsigned char)0x00))
			{
				err = "invalid zlib stored block header";
				return 1;
			}
			len = (unsigned int)frame[pos + 1] | ((unsigned int)frame[pos + 2] << 8);
			nlen = (unsigned int)frame[pos + 3] | ((unsigned int)frame[pos + 4] << 8);
			pos += 5;
			if ((size_t)len != want || nlen != ((~len) & 0xffffu))
			{
				err = "invalid zlib stored block length";
				return 1;
			}
			if (pos + (size_t)len > frame.size())
			{
				err = "truncated zlib stored block data";
				return 1;
			}
			if (len > 0)
			{
				payload.insert(payload.end(), frame.begin() + pos, frame.begin() + (pos + len));
			}
			pos += (size_t)len;
		}
		if (pos + (size_t)CODE_VCS_PACK_ZLIB_ADLER != frame.size())
		{
			err = "invalid zlib adler32 trailer";
			return 1;
		}
		want_adler = code_vcs_pack_get_u32_be(&frame[pos]);
		got_adler = code_vcs_pack_adler32(payload.empty() ? nullptr : &payload[0],
			payload.size());
		if (want_adler != got_adler)
		{
			err = "zlib adler32 mismatch";
			return 1;
		}
		if ((unsigned long long)payload.size() != payload_size)
		{
			err = "zlib payload length mismatch";
			return 1;
		}
		return 0;
	}

	//------------------------------------------------------------------------------
	//P124 RFC1950/RFC1951 codec: fixed Huffman deflate (writer) and full inflate (reader)
	//
	//deflate writer: greedy LZ77 over a 32 KiB window (3 byte hash chains, matches of 3..258
	//bytes) encoded with the RFC1951 fixed Huffman literal/length and distance codes as one
	//final BTYPE=01 block; the zlib wrapper is 78 9C and the adler32 trailer closes the stream.
	//The v3 encoder compares this frame with the canonical stored-block frame and keeps the
	//smaller one, so incompressible data never grows and a v3 payload may legitimately be a
	//stored (BTYPE=00) stream.
	//inflate reader: BTYPE=00 (stored), 01 (fixed) and 10 (dynamic) blocks; the 32 KiB window
	//is the already decoded output (a backwards distance may never exceed the produced bytes),
	//the canonical Huffman construction rejects over-subscribed and (except for the single
	//length one code) incomplete tables, the decoded size may never exceed the declared payload
	//length P (zlib bomb guard) and the stream must end exactly at the last frame byte followed
	//by adler32(P).
	//------------------------------------------------------------------------------

	static const int code_vcs_pack_deflate_max_bits = 15;//RFC1951 code length limit
	static const int code_vcs_pack_deflate_max_lit = 286;//literal/length symbols 0..285
	static const int code_vcs_pack_deflate_max_dist = 30;//distance symbols 0..29
	static const int code_vcs_pack_deflate_fix_lit = 288;//fixed literal/length alphabet
	static const int code_vcs_pack_deflate_fix_dist = 32;//fixed distance alphabet (30/31 unused)
	static const int code_vcs_pack_deflate_length_codes = 29;//length symbols 257..285
	static const int code_vcs_pack_deflate_max_lens = //code lengths of one dynamic block
		code_vcs_pack_deflate_max_lit + code_vcs_pack_deflate_max_dist + 4;

	//RFC1951 3.2.5 length symbols 257..285: base length and extra bit count
	static const unsigned short code_vcs_pack_length_base[29] = {
		3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59,
		67, 83, 99, 115, 131, 163, 195, 227, 258
	};
	static const unsigned char code_vcs_pack_length_extra[29] = {
		0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
	};
	//RFC1951 3.2.5 distance symbols 0..29: base distance and extra bit count
	static const unsigned short code_vcs_pack_dist_base[30] = {
		1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
		257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577
	};
	static const unsigned char code_vcs_pack_dist_extra[30] = {
		0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
		7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13
	};
	//RFC1951 3.2.7 order in which the code length code lengths are stored
	static const unsigned char code_vcs_pack_code_length_order[19] = {
		16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
	};

	//canonical Huffman decoding table: count[len] codes of each length, symbol[] sorted by
	//(length, symbol); symbol[] is sized for the fixed literal/length alphabet, the largest
	//tree the codec builds
	struct code_vcs_pack_huffman
	{
		short count[code_vcs_pack_deflate_max_bits + 1];
		short symbol[code_vcs_pack_deflate_fix_lit];
	};

	//LSB first deflate bit reader over one in-memory frame body
	struct code_vcs_pack_bit_reader
	{
		const unsigned char *data;
		size_t size;
		size_t pos;
		unsigned int buf;
		int have;
		int error;
	};

	//LSB first deflate bit writer (writer side only)
	struct code_vcs_pack_bit_writer
	{
		std::vector<unsigned char> *out;
		unsigned int buf;
		int have;
	};

	static unsigned int code_vcs_pack_bits_get(code_vcs_pack_bit_reader &reader, int need)
	{
		unsigned int value = reader.buf;

		while (reader.have < need)
		{
			if (reader.pos >= reader.size)
			{
				reader.error = 1;
				return 0;
			}
			value |= ((unsigned int)reader.data[reader.pos++]) << reader.have;
			reader.have += 8;
		}
		reader.buf = value >> need;
		reader.have -= need;
		return value & ((1u << need) - 1u);
	}

	//discard the padding bits of the last byte (a stored block header and adler32 are aligned)
	static void code_vcs_pack_bits_align(code_vcs_pack_bit_reader &reader)
	{
		reader.buf = 0;
		reader.have = 0;
	}

	static void code_vcs_pack_bits_put(code_vcs_pack_bit_writer &writer, unsigned int value,
		int bits)
	{
		writer.buf |= (value & ((1u << bits) - 1u)) << writer.have;
		writer.have += bits;
		while (writer.have >= 8)
		{
			writer.out->push_back((unsigned char)(writer.buf & 0xffu));
			writer.buf >>= 8;
			writer.have -= 8;
		}
	}

	static void code_vcs_pack_bits_flush(code_vcs_pack_bit_writer &writer)
	{
		if (writer.have > 0)
		{
			writer.out->push_back((unsigned char)(writer.buf & 0xffu));
			writer.buf = 0;
			writer.have = 0;
		}
	}

	//build one canonical decoding table; 0 ok / -1 over-subscribed / -2 incomplete (an
	//incomplete set is only legal for a single one bit code, `allow_single`)
	static int code_vcs_pack_huff_build(code_vcs_pack_huffman &huffman, const short *lengths,
		int count, int allow_single)
	{
		short offsets[code_vcs_pack_deflate_max_bits + 1];
		int left;
		int max_len = 0;
		int len;
		int symbol;

		for (len = 0; len <= code_vcs_pack_deflate_max_bits; ++len) huffman.count[len] = 0;
		for (symbol = 0; symbol < count; ++symbol) huffman.count[lengths[symbol]]++;
		if (huffman.count[0] == count) return 0;//no codes: decode fails on first use
		left = 1;
		for (len = 1; len <= code_vcs_pack_deflate_max_bits; ++len)
		{
			left <<= 1;
			left -= huffman.count[len];
			if (left < 0) return -1;
			if (huffman.count[len] > 0) max_len = len;
		}
		if (left > 0 && !(allow_single && max_len == 1)) return -2;
		offsets[1] = 0;
		for (len = 1; len < code_vcs_pack_deflate_max_bits; ++len)
		{
			offsets[len + 1] = (short)(offsets[len] + huffman.count[len]);
		}
		for (symbol = 0; symbol < count; ++symbol)
		{
			if (lengths[symbol] != 0)
			{
				huffman.symbol[offsets[lengths[symbol]]++] = (short)symbol;
			}
		}
		return 0;
	}

	//decode one symbol with the canonical (bit by bit) walk; -1 when no table entry matches
	static int code_vcs_pack_huff_decode(code_vcs_pack_bit_reader &reader,
		const code_vcs_pack_huffman &huffman)
	{
		int code = 0;
		int first = 0;
		int index = 0;
		int len;

		for (len = 1; len <= code_vcs_pack_deflate_max_bits; ++len)
		{
			int count;

			code |= (int)code_vcs_pack_bits_get(reader, 1);
			if (reader.error) return -1;
			count = huffman.count[len];
			if (code - count < first) return huffman.symbol[index + (code - first)];
			index += count;
			first += count;
			first <<= 1;
			code <<= 1;
		}
		return -1;
	}

	static unsigned int code_vcs_pack_bit_reverse(unsigned int code, int bits)
	{
		unsigned int result = 0;
		int i;

		for (i = 0; i < bits; ++i)
		{
			result = (result << 1) | (code & 1u);
			code >>= 1;
		}
		return result;
	}

	//RFC1951 3.2.6 fixed literal/length and distance code lengths
	static void code_vcs_pack_fixed_lengths(short *lit_lengths, short *dist_lengths)
	{
		int symbol;

		for (symbol = 0; symbol < 144; ++symbol) lit_lengths[symbol] = 8;
		for (; symbol < 256; ++symbol) lit_lengths[symbol] = 9;
		for (; symbol < 280; ++symbol) lit_lengths[symbol] = 7;
		for (; symbol < code_vcs_pack_deflate_fix_lit; ++symbol) lit_lengths[symbol] = 8;
		for (symbol = 0; symbol < code_vcs_pack_deflate_fix_dist; ++symbol)
		{
			dist_lengths[symbol] = 5;
		}
	}

	//RFC1951 fixed code values (bit reversed: deflate packs codes MSB first, the bit stream is
	//LSB first)
	static void code_vcs_pack_fixed_codes(unsigned int *lit_codes, unsigned int *dist_codes)
	{
		short lengths[code_vcs_pack_deflate_fix_lit];
		short dist_lengths[code_vcs_pack_deflate_fix_dist];
		short counts[code_vcs_pack_deflate_max_bits + 1];
		unsigned int next_code[code_vcs_pack_deflate_max_bits + 1];
		unsigned int code;
		int len;
		int symbol;

		code_vcs_pack_fixed_lengths(lengths, dist_lengths);
		for (len = 0; len <= code_vcs_pack_deflate_max_bits; ++len) counts[len] = 0;
		for (symbol = 0; symbol < code_vcs_pack_deflate_fix_lit; ++symbol)
		{
			counts[lengths[symbol]]++;
		}
		code = 0;
		for (len = 1; len <= code_vcs_pack_deflate_max_bits; ++len)
		{
			code = (code + (unsigned int)counts[len - 1]) << 1;
			next_code[len] = code;
		}
		for (symbol = 0; symbol < code_vcs_pack_deflate_fix_lit; ++symbol)
		{
			lit_codes[symbol] = code_vcs_pack_bit_reverse(next_code[lengths[symbol]]++,
				(lengths[symbol] > 0 ? lengths[symbol] : 0));
		}
		for (symbol = 0; symbol < code_vcs_pack_deflate_fix_dist; ++symbol)
		{
			dist_codes[symbol] = code_vcs_pack_bit_reverse((unsigned int)symbol, 5);
		}
	}

	//3 byte LZ77 hash (the low 15 bits index the 32 KiB chain head table)
	static unsigned int code_vcs_pack_lz_hash(const unsigned char *data)
	{
		return (((((unsigned int)data[0] * 31u) + (unsigned int)data[1]) * 31u) +
			(unsigned int)data[2]) & (CODE_VCS_PACK_DEFLATE_WINDOW - 1u);
	}

	//greedy LZ77 + fixed Huffman frame (zlib header 78 9C, one final BTYPE=01 block, adler32)
	static int code_vcs_pack_zlib_deflate_encode(const std::vector<unsigned char> &payload,
		std::vector<unsigned char> &frame)
	{
		short lit_lengths[code_vcs_pack_deflate_fix_lit];
		short dist_lengths[code_vcs_pack_deflate_fix_dist];
		unsigned int lit_codes[code_vcs_pack_deflate_fix_lit];
		unsigned int dist_codes[code_vcs_pack_deflate_fix_dist];
		std::vector<int> head((size_t)CODE_VCS_PACK_DEFLATE_WINDOW, -1);
		std::vector<int> prev((size_t)CODE_VCS_PACK_DEFLATE_WINDOW, -1);
		size_t window_mask = (size_t)(CODE_VCS_PACK_DEFLATE_WINDOW - 1u);
		code_vcs_pack_bit_writer writer;
		size_t size = payload.size();
		size_t pos = 0;
		unsigned int adler;

		frame.clear();
		frame.reserve(size + size / 8 + 64);
		code_vcs_pack_fixed_lengths(lit_lengths, dist_lengths);
		code_vcs_pack_fixed_codes(lit_codes, dist_codes);
		frame.push_back((unsigned char)CODE_VCS_PACK_ZLIB_CMF);
		frame.push_back((unsigned char)CODE_VCS_PACK_ZLIB_FLG_DEFLATE);
		writer.out = &frame;
		writer.buf = 0;
		writer.have = 0;
		code_vcs_pack_bits_put(writer, 1u, 1);//BFINAL
		code_vcs_pack_bits_put(writer, 1u, 2);//BTYPE=01: fixed Huffman
		while (pos < size)
		{
			int best_len = 0;
			size_t best_dist = 0;
			int candidate = -1;
			size_t max_len = size - pos;

			if (max_len > (size_t)CODE_VCS_PACK_DEFLATE_MAX_MATCH)
			{
				max_len = (size_t)CODE_VCS_PACK_DEFLATE_MAX_MATCH;
			}
			if (pos + (size_t)CODE_VCS_PACK_DEFLATE_MIN_MATCH <= size)
			{
				unsigned int hash = code_vcs_pack_lz_hash(&payload[pos]);
				int chain = 0;

				candidate = head[hash];
				prev[pos & window_mask] = candidate;
				head[hash] = (int)pos;
				while (candidate >= 0 && chain < 64 &&
					pos - (size_t)candidate <= (size_t)CODE_VCS_PACK_DEFLATE_WINDOW)
				{
					size_t len = 0;

					while (len < max_len &&
						payload[(size_t)candidate + len] == payload[pos + len])
					{
						++len;
					}
					if ((int)len > best_len &&
						len >= (size_t)CODE_VCS_PACK_DEFLATE_MIN_MATCH)
					{
						best_len = (int)len;
						best_dist = pos - (size_t)candidate;
						if (len >= max_len) break;
					}
					candidate = prev[(size_t)candidate & window_mask];
					++chain;
				}
			}
			if (best_len >= (int)CODE_VCS_PACK_DEFLATE_MIN_MATCH)
			{
				size_t i;
				int code = code_vcs_pack_deflate_length_codes - 1;

				while (code > 0 &&
					(size_t)code_vcs_pack_length_base[code] > (size_t)best_len)
				{
					--code;
				}
				for (i = 1; i < (size_t)best_len; ++i)
				{
					size_t at = pos + i;

					if (at + (size_t)CODE_VCS_PACK_DEFLATE_MIN_MATCH <= size)
					{
						unsigned int hash = code_vcs_pack_lz_hash(&payload[at]);

						prev[at & window_mask] = head[hash];
						head[hash] = (int)at;
					}
				}
				code_vcs_pack_bits_put(writer, lit_codes[257 + code],
					(int)lit_lengths[257 + code]);
				code_vcs_pack_bits_put(writer,
					(unsigned int)(best_len - (int)code_vcs_pack_length_base[code]),
					(int)code_vcs_pack_length_extra[code]);
				code = code_vcs_pack_deflate_max_dist - 1;
				while (code > 0 && (size_t)code_vcs_pack_dist_base[code] > best_dist)
				{
					--code;
				}
				code_vcs_pack_bits_put(writer, dist_codes[code], 5);
				code_vcs_pack_bits_put(writer,
					(unsigned int)(best_dist - (size_t)code_vcs_pack_dist_base[code]),
					(int)code_vcs_pack_dist_extra[code]);
				pos += (size_t)best_len;
			}
			else
			{
				code_vcs_pack_bits_put(writer, lit_codes[payload[pos]],
					(int)lit_lengths[payload[pos]]);
				++pos;
			}
		}
		code_vcs_pack_bits_put(writer, lit_codes[256], (int)lit_lengths[256]);
		code_vcs_pack_bits_flush(writer);
		adler = code_vcs_pack_adler32(payload.empty() ? nullptr : &payload[0], payload.size());
		frame.insert(frame.end(), (size_t)CODE_VCS_PACK_ZLIB_ADLER, 0);
		code_vcs_pack_put_u32_be(&frame[frame.size() - CODE_VCS_PACK_ZLIB_ADLER], adler);
		return 0;
	}

	static int code_vcs_pack_inflate_stored(code_vcs_pack_bit_reader &reader,
		std::vector<unsigned char> &out, size_t out_limit, std::string &err)
	{
		unsigned int len;
		unsigned int nlen;

		code_vcs_pack_bits_align(reader);
		if (reader.pos + 4 > reader.size)
		{
			err = "truncated deflate stored block";
			return 1;
		}
		len = (unsigned int)reader.data[reader.pos] |
			((unsigned int)reader.data[reader.pos + 1] << 8);
		nlen = (unsigned int)reader.data[reader.pos + 2] |
			((unsigned int)reader.data[reader.pos + 3] << 8);
		reader.pos += 4;
		if (nlen != ((~len) & 0xffffu))
		{
			err = "invalid deflate stored block length";
			return 1;
		}
		if ((size_t)len > reader.size - reader.pos)
		{
			err = "truncated deflate stored block data";
			return 1;
		}
		if ((size_t)len > out_limit - out.size())
		{
			err = "deflate output too large";
			return 1;
		}
		if (len > 0)
		{
			out.insert(out.end(), reader.data + reader.pos,
				reader.data + (reader.pos + (size_t)len));
		}
		reader.pos += (size_t)len;
		return 0;
	}

	static int code_vcs_pack_inflate_codes(code_vcs_pack_bit_reader &reader,
		const code_vcs_pack_huffman &lit, const code_vcs_pack_huffman &dist,
		std::vector<unsigned char> &out, size_t out_limit, std::string &err)
	{
		for (;;)
		{
			int symbol = code_vcs_pack_huff_decode(reader, lit);

			if (symbol < 0)
			{
				err = "invalid deflate huffman code";
				return 1;
			}
			if (symbol < 256)
			{
				if (out.size() >= out_limit)
				{
					err = "deflate output too large";
					return 1;
				}
				out.push_back((unsigned char)symbol);
			}
			else if (symbol == 256)
			{
				return 0;
			}
			else
			{
				int length;
				int distance;
				int code = symbol - 257;
				size_t copied = 0;

				if (code >= code_vcs_pack_deflate_length_codes)
				{
					err = "invalid deflate length code";
					return 1;
				}
				length = (int)code_vcs_pack_length_base[code] +
					(int)code_vcs_pack_bits_get(reader,
						(int)code_vcs_pack_length_extra[code]);
				if (reader.error)
				{
					err = "truncated deflate stream";
					return 1;
				}
				code = code_vcs_pack_huff_decode(reader, dist);
				if (code < 0 || code >= code_vcs_pack_deflate_max_dist)
				{
					err = "invalid deflate distance code";
					return 1;
				}
				distance = (int)code_vcs_pack_dist_base[code] +
					(int)code_vcs_pack_bits_get(reader,
						(int)code_vcs_pack_dist_extra[code]);
				if (reader.error)
				{
					err = "truncated deflate stream";
					return 1;
				}
				if (distance <= 0 || (size_t)distance > out.size())
				{
					err = "deflate distance too far back";
					return 1;
				}
				if ((size_t)length > out_limit - out.size())
				{
					err = "deflate output too large";
					return 1;
				}
				while (copied < (size_t)length)
				{
					out.push_back(out[out.size() - (size_t)distance]);
					++copied;
				}
			}
		}
	}

	static int code_vcs_pack_inflate_fixed(code_vcs_pack_bit_reader &reader,
		std::vector<unsigned char> &out, size_t out_limit, std::string &err)
	{
		code_vcs_pack_huffman lit;
		code_vcs_pack_huffman dist;
		short lit_lengths[code_vcs_pack_deflate_fix_lit];
		short dist_lengths[code_vcs_pack_deflate_fix_dist];

		code_vcs_pack_fixed_lengths(lit_lengths, dist_lengths);
		if (code_vcs_pack_huff_build(lit, lit_lengths, code_vcs_pack_deflate_fix_lit, 0) != 0 ||
			code_vcs_pack_huff_build(dist, dist_lengths, code_vcs_pack_deflate_fix_dist, 0) != 0)
		{
			err = "invalid deflate fixed code";
			return 1;
		}
		return code_vcs_pack_inflate_codes(reader, lit, dist, out, out_limit, err);
	}

	static int code_vcs_pack_inflate_dynamic(code_vcs_pack_bit_reader &reader,
		std::vector<unsigned char> &out, size_t out_limit, std::string &err)
	{
		code_vcs_pack_huffman len_code;
		code_vcs_pack_huffman lit;
		code_vcs_pack_huffman dist;
		short lengths[code_vcs_pack_deflate_max_lens];
		int nlen;
		int ndist;
		int ncode;
		int index;
		int i;

		nlen = (int)code_vcs_pack_bits_get(reader, 5) + 257;
		ndist = (int)code_vcs_pack_bits_get(reader, 5) + 1;
		ncode = (int)code_vcs_pack_bits_get(reader, 4) + 4;
		if (reader.error || nlen > code_vcs_pack_deflate_max_lit ||
			ndist > code_vcs_pack_deflate_max_dist)
		{
			err = "invalid deflate block header";
			return 1;
		}
		for (i = 0; i < code_vcs_pack_deflate_max_lens; ++i) lengths[i] = 0;
		for (i = 0; i < ncode; ++i)
		{
			lengths[code_vcs_pack_code_length_order[i]] =
				(short)code_vcs_pack_bits_get(reader, 3);
		}
		if (reader.error)
		{
			err = "truncated deflate stream";
			return 1;
		}
		if (code_vcs_pack_huff_build(len_code, lengths, 19, 0) != 0)
		{
			err = "invalid deflate code length code";
			return 1;
		}
		index = 0;
		while (index < nlen + ndist)
		{
			int symbol = code_vcs_pack_huff_decode(reader, len_code);
			int repeat;
			short value = 0;

			if (symbol < 0)
			{
				err = "invalid deflate code lengths";
				return 1;
			}
			if (symbol < 16)
			{
				lengths[index++] = (short)symbol;
				continue;
			}
			if (symbol == 16)
			{
				if (index == 0)
				{
					err = "invalid deflate code lengths";
					return 1;
				}
				value = lengths[index - 1];
				repeat = 3 + (int)code_vcs_pack_bits_get(reader, 2);
			}
			else if (symbol == 17)
			{
				repeat = 3 + (int)code_vcs_pack_bits_get(reader, 3);
			}
			else
			{
				repeat = 11 + (int)code_vcs_pack_bits_get(reader, 7);
			}
			if (reader.error)
			{
				err = "truncated deflate stream";
				return 1;
			}
			if (index + repeat > nlen + ndist)
			{
				err = "invalid deflate code lengths";
				return 1;
			}
			while (repeat-- > 0) lengths[index++] = value;
		}
		if (lengths[256] == 0)
		{
			err = "invalid deflate code lengths";
			return 1;
		}
		if (code_vcs_pack_huff_build(lit, lengths, nlen, 1) != 0)
		{
			err = "invalid deflate literal code";
			return 1;
		}
		if (code_vcs_pack_huff_build(dist, lengths + nlen, ndist, 1) != 0)
		{
			err = "invalid deflate distance code";
			return 1;
		}
		return code_vcs_pack_inflate_codes(reader, lit, dist, out, out_limit, err);
	}

	//inflate one complete zlib (RFC1950) stream and check it against the declared payload
	//length P; the header, the block structure, the decoded size (never beyond P), the exact
	//consumed frame size and the adler32 trailer are all validated. `size_known` is set for
	//the container reader (P is exact) and clear for Ccode_vcs_pack::inflate_zlib (P is only
	//the output limit of the translation layer)
	static int code_vcs_pack_zlib_inflate(const std::vector<unsigned char> &frame,
		unsigned long long payload_size, int size_known,
		std::vector<unsigned char> &payload, std::string &err)
	{
		code_vcs_pack_bit_reader reader;
		unsigned int cmf;
		unsigned int flg;
		unsigned int want_adler;
		unsigned int got_adler;
		int final = 0;

		payload.clear();
		err.clear();
		if (frame.size() < 2)
		{
			err = "invalid zlib header";
			return 1;
		}
		cmf = (unsigned int)frame[0];
		flg = (unsigned int)frame[1];
		if ((cmf & 0x0fu) != 8)
		{
			err = "invalid zlib compression method";
			return 1;
		}
		if (((cmf >> 4) & 0x0fu) > 7)
		{
			err = "invalid zlib window size";
			return 1;
		}
		if (((cmf << 8) | flg) % 31u != 0)
		{
			err = "invalid zlib header check";
			return 1;
		}
		if ((flg & 0x20u) != 0)
		{
			err = "invalid zlib preset dictionary";
			return 1;
		}
		reader.data = &frame[0] + 2;
		reader.size = frame.size() - 2;
		reader.pos = 0;
		reader.buf = 0;
		reader.have = 0;
		reader.error = 0;
		if (size_known) payload.reserve((size_t)payload_size);
		else payload.reserve(frame.size() < 4096 ? frame.size() : 4096);
		while (!final)
		{
			unsigned int block_type;

			final = (int)code_vcs_pack_bits_get(reader, 1);
			block_type = code_vcs_pack_bits_get(reader, 2);
			if (reader.error)
			{
				err = "truncated deflate stream";
				return 1;
			}
			if (block_type == 0)
			{
				if (code_vcs_pack_inflate_stored(reader, payload, (size_t)payload_size, err) != 0)
				{
					return 1;
				}
			}
			else if (block_type == 1)
			{
				if (code_vcs_pack_inflate_fixed(reader, payload, (size_t)payload_size, err) != 0)
				{
					return 1;
				}
			}
			else if (block_type == 2)
			{
				if (code_vcs_pack_inflate_dynamic(reader, payload, (size_t)payload_size,
					err) != 0)
				{
					return 1;
				}
			}
			else
			{
				err = "invalid deflate block type";
				return 1;
			}
		}
		code_vcs_pack_bits_align(reader);
		if (reader.pos + (size_t)CODE_VCS_PACK_ZLIB_ADLER > reader.size)
		{
			err = "truncated zlib adler32";
			return 1;
		}
		want_adler = code_vcs_pack_get_u32_be(reader.data + reader.pos);
		reader.pos += (size_t)CODE_VCS_PACK_ZLIB_ADLER;
		if (reader.pos != reader.size)
		{
			err = "zlib stream size mismatch";
			return 1;
		}
		if (size_known && (unsigned long long)payload.size() != payload_size)
		{
			err = "zlib payload length mismatch";
			return 1;
		}
		got_adler = code_vcs_pack_adler32(payload.empty() ? nullptr : &payload[0],
			payload.size());
		if (want_adler != got_adler)
		{
			err = "zlib adler32 mismatch";
			return 1;
		}
		return 0;
	}

	//v3 encoder: real deflate when it is smaller, otherwise the canonical stored frame
	static int code_vcs_pack_zlib_encode(const std::vector<unsigned char> &payload,
		std::vector<unsigned char> &frame)
	{
		std::vector<unsigned char> stored;
		std::vector<unsigned char> deflated;

		if (code_vcs_pack_zlib_stored_encode(payload, stored) != 0) return 1;
		if (code_vcs_pack_zlib_deflate_encode(payload, deflated) != 0) return 1;
		if (deflated.size() < stored.size()) frame.swap(deflated);
		else frame.swap(stored);
		return 0;
	}

	//P126: inflate one complete zlib stream when the decoded size is not known in advance (a
	//git pack object carries its size in the pack header, the translation layer checks it);
	//the whole input must be consumed, so a caller can cut the compressed range exactly
	int Ccode_vcs_pack::inflate_zlib(const std::string &in, std::string &out,
		std::string &err)
	{
		std::vector<unsigned char> frame(in.begin(), in.end());
		std::vector<unsigned char> payload;
		unsigned long long limit;

		out.clear();
		err.clear();
		limit = (unsigned long long)frame.size() * CODE_VCS_PACK_INFLATE_MAX_RATIO + 64;
		if (limit > CODE_VCS_PACK_INFLATE_MAX_OUTPUT) limit = CODE_VCS_PACK_INFLATE_MAX_OUTPUT;
		if (code_vcs_pack_zlib_inflate(frame, limit, 0, payload, err) != 0) return 1;
		if (!payload.empty()) out.assign((const char *)&payload[0], payload.size());
		return 0;
	}

	//P127: encode one complete zlib stream for the reverse git export; the v3 encoder is the
	//same one that writes the pack payloads (fixed Huffman deflate, the canonical stored frame
	//when it is smaller), so the result is a standard RFC1950 stream that git and inflate_zlib
	//both accept. A git object file is exactly "<type> <size>\0<payload>" deflated this way.
	int Ccode_vcs_pack::deflate_zlib(const std::string &in, std::string &out,
		std::string &err)
	{
		std::vector<unsigned char> payload(in.begin(), in.end());
		std::vector<unsigned char> frame;

		out.clear();
		err.clear();
		if (payload.size() > CODE_VCS_MAX_FILE)
		{
			err = "payload too large";
			return 1;
		}
		if (code_vcs_pack_zlib_encode(payload, frame) != 0)
		{
			err = "can not encode zlib stream";
			return 1;
		}
		if (!frame.empty()) out.assign((const char *)&frame[0], frame.size());
		return 0;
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

	//read magic/version/count of objects.pack or objects.pack.idx; the version itself is
	//validated by the caller because a pack may be version 3 (written), version 2 (P123
	//stored-block frames) or version 1 (P121/P122 verbatim payload)
	static int code_vcs_pack_read_container_header(FILE *fp, unsigned long long size,
		const char *magic, const char *kind, unsigned int &version, unsigned int &count,
		std::string &err)
	{
		unsigned char header[CODE_VCS_PACK_HEADER];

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
		unsigned int &version, unsigned int &count, std::string &err)
	{
		if (size < (unsigned long long)(CODE_VCS_PACK_HEADER + CODE_VCS_PACK_TRAILER))
		{
			err = "pack too small";
			return 1;
		}
		version = 0;
		if (code_vcs_pack_read_container_header(fp, size, CODE_VCS_PACK_MAGIC, "pack",
			version, count, err) != 0)
		{
			return 1;
		}
		if (version != CODE_VCS_PACK_VERSION &&
			version != CODE_VCS_PACK_VERSION_STORED &&
			version != CODE_VCS_PACK_VERSION_LEGACY)
		{
			err = "unsupported pack version: " +
				code_vcs_pack_num_text((unsigned long long)version);
			return 1;
		}
		return 0;
	}

	static int code_vcs_pack_read_index_header(FILE *fp, unsigned long long size,
		unsigned int &count, std::string &err)
	{
		unsigned long long expected;
		unsigned int version = 0;

		if (size < (unsigned long long)CODE_VCS_PACK_INDEX_HEADER)
		{
			err = "index too small";
			return 1;
		}
		if (code_vcs_pack_read_container_header(fp, size, CODE_VCS_PACK_INDEX_MAGIC, "index",
			version, count, err) != 0)
		{
			return 1;
		}
		if (version != CODE_VCS_PACK_INDEX_VERSION)
		{
			err = "unsupported index version: " +
				code_vcs_pack_num_text((unsigned long long)version);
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
			//the smallest record header (41 bytes) is the lower bound here; the version aware
			//header size is re-checked by code_vcs_pack_read_record
			unsigned long long limit;
			if (pack_size < (unsigned long long)(CODE_VCS_PACK_HEADER + CODE_VCS_PACK_TRAILER))
			{
				err = "pack too small";
				entries.clear();
				return 1;
			}
			limit = pack_size - (unsigned long long)CODE_VCS_PACK_TRAILER;
			if (entries[i].offset < (unsigned long long)CODE_VCS_PACK_HEADER ||
				entries[i].offset > limit ||
				(unsigned long long)CODE_VCS_PACK_RECORD_HEADER > limit - entries[i].offset)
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
		if (found)
		{
			unsigned long long limit;
			if (pack_size < (unsigned long long)(CODE_VCS_PACK_HEADER + CODE_VCS_PACK_TRAILER))
			{
				found = false;
			}
			else
			{
				limit = pack_size - (unsigned long long)CODE_VCS_PACK_TRAILER;
				if (offset < (unsigned long long)CODE_VCS_PACK_HEADER || offset > limit ||
					(unsigned long long)CODE_VCS_PACK_RECORD_HEADER > limit - offset)
				{
					found = false;
				}
			}
			if (!found) offset = 0;
		}
		return 0;
	}

	//------------------------------------------------------------------------------
	//record, envelope and hash helpers
	//------------------------------------------------------------------------------

	//record header size by pack version (the payload length P is always at +33; v3 appends the
	//compressed frame length C at +41 because a real deflate stream is not derivable from P)
	static size_t code_vcs_pack_record_header_size(unsigned int version)
	{
		if (version == CODE_VCS_PACK_VERSION) return (size_t)CODE_VCS_PACK_RECORD_HEADER_V3;
		if (version == CODE_VCS_PACK_VERSION_STORED ||
			version == CODE_VCS_PACK_VERSION_LEGACY)
		{
			return (size_t)CODE_VCS_PACK_RECORD_HEADER;
		}
		return 0;
	}

	//sanity bound of one v3 compressed frame: twice the payload plus slack covers every stream
	//the local encoder or zlib/git emits (stored: P + 5 * blocks + 6, literal Huffman below
	//15/8 * P), so an absurd C is rejected before a frame buffer is allocated
	static int code_vcs_pack_deflate_max_size(unsigned long long payload_size,
		unsigned long long &max_size)
	{
		max_size = 0;
		if (payload_size > (unsigned long long)CODE_VCS_MAX_FILE) return 1;
		max_size = payload_size * 2ull + 4096ull;
		return 0;
	}

	//read one record at `offset`: type byte, raw 32 byte oid, payload length and payload.
	//version 1 stores the payload verbatim (stored_size = P); version 2 stores one canonical
	//zlib stored-block frame whose size is a pure function of P; version 3 stores the explicit
	//compressed length C followed by a zlib stream that is inflated and checked against P.
	//The caller checks the oid against the index and advances the record area by stored_size.
	static int code_vcs_pack_read_record(FILE *fp, unsigned long long pack_size,
		unsigned int pack_version, unsigned long long offset,
		std::vector<unsigned char> &raw_oid, unsigned int &type,
		std::vector<unsigned char> &payload, unsigned long long &stored_size,
		std::string &err)
	{
		unsigned char head[CODE_VCS_PACK_RECORD_HEADER_V3];
		unsigned long long payload_size;
		unsigned long long compressed_size = 0;
		unsigned long long frame_offset;
		size_t header_size;
		std::string name;

		raw_oid.clear();
		payload.clear();
		stored_size = 0;
		type = 0;
		header_size = code_vcs_pack_record_header_size(pack_version);
		if (header_size == 0)
		{
			err = "unsupported pack version: " +
				code_vcs_pack_num_text((unsigned long long)pack_version);
			return 1;
		}
		if (offset < (unsigned long long)CODE_VCS_PACK_HEADER ||
			offset > pack_size - (unsigned long long)CODE_VCS_PACK_TRAILER ||
			header_size > (size_t)(pack_size -
				(unsigned long long)CODE_VCS_PACK_TRAILER - offset))
		{
			err = "record offset out of range";
			return 1;
		}
		if (code_vcs_pack_read_at(fp, offset, head, header_size) != 0)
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
		if (pack_version == CODE_VCS_PACK_VERSION_LEGACY)
		{
			stored_size = payload_size;
		}
		else if (pack_version == CODE_VCS_PACK_VERSION_STORED)
		{
			if (code_vcs_pack_zlib_stored_size(payload_size, stored_size) != 0)
			{
				err = "object payload too large";
				return 1;
			}
		}
		else
		{
			unsigned long long max_size = 0;

			compressed_size = code_vcs_pack_get_u64(head + 41);
			if (code_vcs_pack_deflate_max_size(payload_size, max_size) != 0 ||
				compressed_size > max_size)
			{
				err = "compressed payload too large";
				return 1;
			}
			stored_size = compressed_size;
		}
		if (stored_size > pack_size - (unsigned long long)CODE_VCS_PACK_TRAILER - offset -
			(unsigned long long)header_size)
		{
			err = "object payload out of range";
			return 1;
		}
		frame_offset = offset + (unsigned long long)header_size;
		if (pack_version == CODE_VCS_PACK_VERSION_LEGACY)
		{
			if (payload_size > 0)
			{
				payload.assign((size_t)payload_size, 0);
				if (code_vcs_pack_read_at(fp, frame_offset, &payload[0],
					(size_t)payload_size) != 0)
				{
					err = "can not read object payload";
					return 1;
				}
			}
			return 0;
		}
		{
			std::vector<unsigned char> frame((size_t)stored_size, 0);
			std::string decode_err;

			if (stored_size > 0 &&
				code_vcs_pack_read_at(fp, frame_offset, &frame[0], (size_t)stored_size) != 0)
			{
				err = "can not read compressed payload";
				return 1;
			}
			if (pack_version == CODE_VCS_PACK_VERSION_STORED)
			{
				if (code_vcs_pack_zlib_stored_decode(frame, payload_size, payload,
					decode_err) != 0)
				{
					err = decode_err;
					return 1;
				}
			}
			else if (code_vcs_pack_zlib_inflate(frame, payload_size, 1, payload,
				decode_err) != 0)
			{
				err = decode_err;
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
	//pack writer (version 3 records with real deflate payloads, same directory temporary file
	//+ rename; the index is written next to it)
	//------------------------------------------------------------------------------

	static bool code_vcs_pack_object_less(const code_vcs_pack_new_object &a,
		const code_vcs_pack_new_object &b)
	{
		return a.oid < b.oid;
	}

	//write all objects (sorted by oid, one version 3 record each) into a temporary pack under
	//<repo>/.code and append the SHA-256 trailer; the caller renames it over objects.pack
	static int code_vcs_pack_write_pack_temp(const std::string &repo_dir,
		std::vector<code_vcs_pack_new_object> &objects, std::string &tmp_pack,
		unsigned long long &pack_bytes, std::vector<code_vcs_pack_entry> &entries,
		std::string &err)
	{
		unsigned char header[CODE_VCS_PACK_HEADER];
		unsigned char record[CODE_VCS_PACK_RECORD_HEADER_V3];
		unsigned char trailer[CODE_VCS_PACK_TRAILER];
		std::vector<unsigned char> raw_oid;
		std::vector<unsigned char> trailer_bytes;
		std::vector<unsigned char> frame;
		std::string hex;
		unsigned long long offset;
		FILE *fp = nullptr;
		size_t i;

		tmp_pack.clear();
		pack_bytes = 0;
		entries.clear();
		if (objects.size() > (size_t)CODE_VCS_PACK_MAX_OBJECTS)
		{
			err = "too many objects in one pack: " + code_vcs_pack_num_text(
				(unsigned long long)objects.size());
			return 1;
		}
		std::sort(objects.begin(), objects.end(), code_vcs_pack_object_less);
		for (i = 1; i < objects.size(); ++i)
		{
			if (!(objects[i - 1].oid < objects[i].oid))
			{
				err = "duplicate object name: " + objects[i].oid;
				return 1;
			}
		}
		if (code_vcs_open_temp(repo_dir, "objects.pack_", tmp_pack, &fp) != 0)
		{
			err = "can not create temporary pack under: " + repo_dir;
			return 1;
		}
		memcpy(header, CODE_VCS_PACK_MAGIC, 4);
		code_vcs_pack_put_u32(header + 4, CODE_VCS_PACK_VERSION);
		code_vcs_pack_put_u32(header + 8, (unsigned int)objects.size());
		if (code_vcs_write_stream(fp, header, sizeof(header)) != 0)
		{
			err = "can not write pack header";
			return code_vcs_pack_cleanup(fp, tmp_pack);
		}
		offset = (unsigned long long)CODE_VCS_PACK_HEADER;
		for (i = 0; i < objects.size(); ++i)
		{
			code_vcs_pack_entry entry;

			if (!code_vcs_hex_to_bytes(objects[i].oid, raw_oid) || raw_oid.size() != 32)
			{
				err = "invalid object name: " + objects[i].oid;
				return code_vcs_pack_cleanup(fp, tmp_pack);
			}
			if (code_vcs_pack_zlib_encode(objects[i].payload, frame) != 0)
			{
				err = "can not encode object payload: " + objects[i].oid;
				return code_vcs_pack_cleanup(fp, tmp_pack);
			}
			record[0] = (unsigned char)objects[i].type;
			memcpy(record + 1, &raw_oid[0], 32);
			code_vcs_pack_put_u64(record + 33,
				(unsigned long long)objects[i].payload.size());
			code_vcs_pack_put_u64(record + 41, (unsigned long long)frame.size());
			if (code_vcs_write_stream(fp, record, sizeof(record)) != 0 ||
				code_vcs_write_stream(fp, frame.empty() ? nullptr : &frame[0],
					frame.size()) != 0)
			{
				err = "can not write pack record: " + objects[i].oid;
				return code_vcs_pack_cleanup(fp, tmp_pack);
			}
			entry.oid = objects[i].oid;
			entry.offset = offset;
			entries.push_back(entry);
			offset += (unsigned long long)CODE_VCS_PACK_RECORD_HEADER_V3 +
				(unsigned long long)frame.size();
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
		code_vcs_pack_put_u32(header + 4, CODE_VCS_PACK_INDEX_VERSION);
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
	//full pack verification (header, index, records, v1 verbatim payload, v2 canonical
	//stored-block frame, v3 inflate of the zlib stream against P, envelope hashes, trailer
	//checksum); the accepted pack version is reported to the caller
	//------------------------------------------------------------------------------

	static int code_vcs_pack_verify_file(const std::string &repo_dir,
		std::vector<code_vcs_pack_entry> *entries_out, unsigned long long &objects,
		unsigned int &version, std::string &err)
	{
		std::string pack_path = code_vcs_pack_path_of(repo_dir);
		std::string idx_path = code_vcs_pack_index_path_of(repo_dir);
		std::vector<code_vcs_pack_entry> entries;
		std::vector<code_vcs_pack_entry> by_offset;
		unsigned long long pack_size = 0;
		unsigned long long expected;
		unsigned int pack_count = 0;
		size_t header_size;
		FILE *fp = nullptr;
		size_t i;

		objects = 0;
		version = 0;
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
		if (code_vcs_pack_read_pack_header(fp, pack_size, version, pack_count, err) != 0)
		{
			fclose(fp);
			return 1;
		}
		header_size = code_vcs_pack_record_header_size(version);
		if (header_size == 0)
		{
			fclose(fp);
			err = "unsupported pack version: " +
				code_vcs_pack_num_text((unsigned long long)version);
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
			unsigned long long stored_size = 0;
			std::string hex;
			std::string hash_err;

			if (by_offset[i].offset != expected)
			{
				fclose(fp);
				err = "record offset mismatch at: " + by_offset[i].oid;
				return 1;
			}
			if (code_vcs_pack_read_record(fp, pack_size, version, by_offset[i].offset,
				raw_oid, type, payload, stored_size, err) != 0)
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
			expected = by_offset[i].offset + (unsigned long long)header_size + stored_size;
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
		unsigned long long stored_size = 0;
		unsigned int version = 0;
		unsigned int count = 0;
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
		if (code_vcs_pack_read_pack_header(fp, pack_size, version, count, err) != 0)
		{
			fclose(fp);
			return 1;
		}
		if (code_vcs_pack_read_record(fp, pack_size, version, offset, raw_oid, type, payload,
			stored_size, err) != 0)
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
	//object sourcing helpers shared by pack and repack: read one loose object file and
	//decode the verified records of an existing pack (v1 verbatim / v2 stored-block frame /
	//v3 real deflate stream)
	//------------------------------------------------------------------------------

	//read one loose object file (raw "<type> <size>\0<payload>" bytes) into a writer object;
	//the error texts are the ones "pack" already printed in P121
	static int code_vcs_pack_read_loose_object(Ccode_vcs_odb &odb, const std::string &oid,
		const std::string &path, code_vcs_pack_new_object &object, std::string &err)
	{
		std::vector<unsigned char> blob;
		std::vector<unsigned char> payload;
		std::string type_name;
		unsigned long long payload_size = 0;
		size_t payload_offset = 0;
		unsigned int type = 0;
		int ret;

		err.clear();
		object.oid = oid;
		object.type = 0;
		object.payload.clear();
		ret = odb.read_file(path, blob, CODE_VCS_MAX_FILE + CODE_VCS_MAX_HEADER);
		if (ret == 1)
		{
			err = "object too large: " + oid;
			return 1;
		}
		if (ret != 0)
		{
			err = "can not read loose object: " + oid;
			return 1;
		}
		if (code_vcs_parse_header(blob, type_name, payload_size, payload_offset) != 0)
		{
			err = "corrupt object: " + oid + ": invalid object header";
			return 1;
		}
		if (code_vcs_pack_type_value(type_name, type) != 0)
		{
			err = "corrupt object: " + oid + ": invalid object type";
			return 1;
		}
		object.type = type;
		payload.assign(blob.begin() + payload_offset, blob.end());
		object.payload.swap(payload);
		return 0;
	}

	//decode the records of an already verified pack; when `keep` is not null only the records
	//whose object name is inside that set are read, so repack never inflates a dropped record
	static int code_vcs_pack_read_pack_objects(FILE *fp, unsigned long long pack_size,
		unsigned int version, const std::vector<code_vcs_pack_entry> &entries,
		const std::map<std::string, char> *keep,
		std::vector<code_vcs_pack_new_object> &objects, std::string &err)
	{
		size_t i;

		objects.clear();
		for (i = 0; i < entries.size(); ++i)
		{
			code_vcs_pack_new_object object;
			std::vector<unsigned char> raw_oid;
			std::vector<unsigned char> payload;
			unsigned long long stored_size = 0;
			unsigned int type = 0;

			if (keep && keep->find(entries[i].oid) == keep->end()) continue;
			if (code_vcs_pack_read_record(fp, pack_size, version, entries[i].offset, raw_oid,
				type, payload, stored_size, err) != 0)
			{
				err = "record at " + entries[i].oid + ": " + err;
				return 1;
			}
			if (code_vcs_bytes_to_hex(raw_oid.empty() ? nullptr : &raw_oid[0],
				raw_oid.size()) != entries[i].oid)
			{
				err = "object oid mismatch: " + entries[i].oid;
				return 1;
			}
			object.oid = entries[i].oid;
			object.type = type;
			object.payload.swap(payload);
			objects.push_back(object);
		}
		return 0;
	}

	//------------------------------------------------------------------------------
	//P136: fold the loose objects of an explicit repository directory into its existing
	//objects.pack (the remote push transport calls this on the remote .code, so a packed
	//remote stays one cumulative pack instead of regrowing a loose tree)
	//------------------------------------------------------------------------------

	int code_vcs_pack_merge_repo(const std::string &repo_dir, unsigned long long &packed,
		unsigned long long &objects, unsigned long long &removed, std::string &err)
	{
		std::string pack_path;
		std::string idx_path;
		std::string objects_dir;
		std::vector<std::string> oids;
		std::vector<std::string> paths;
		std::vector<std::string> fan_dirs;
		std::vector<code_vcs_pack_entry> old_entries;
		std::vector<code_vcs_pack_entry> entries;
		std::vector<code_vcs_pack_new_object> pack_objects;
		std::vector<code_vcs_pack_new_object> merged;
		std::map<std::string, char> kept;
		std::string tmp_pack;
		std::string tmp_idx;
		unsigned long long old_objects = 0;
		unsigned long long old_size = 0;
		unsigned long long pack_bytes = 0;
		unsigned int old_version = 0;
		size_t added = 0;
		size_t i;
		FILE *old_fp = nullptr;
		Ccode_vcs_odb odb;
		bool has_pack;
		bool has_index;

		packed = 0;
		objects = 0;
		removed = 0;
		err.clear();
		if (repo_dir.empty())
		{
			err = "empty repository path";
			return 1;
		}
		pack_path = code_vcs_pack_path_of(repo_dir);
		idx_path = code_vcs_pack_index_path_of(repo_dir);
		has_pack = code_vcs_file_exists(pack_path);
		has_index = code_vcs_file_exists(idx_path);
		if (!has_pack && !has_index) return 0;//no pack: a push must never create one
		if (!has_pack || !has_index)
		{
			err = "incomplete packed object store: " + repo_dir;
			return 1;
		}
		//the old pair is verified completely before anything is written: a corrupt container
		//fails the merge with the old pack, index and loose files untouched
		if (code_vcs_pack_verify_file(repo_dir, &old_entries, old_objects, old_version,
			err) != 0) return 1;
		objects = old_objects;
		objects_dir = code_vcs_join(repo_dir, "objects");
		if (code_vcs_dir_exists(objects_dir))
		{
			if (code_vcs_pack_list_loose(repo_dir, oids, paths, fan_dirs, err) != 0) return 1;
		}
		if (oids.empty()) return 0;//nothing to fold: the pack pair stays byte identical
		if (code_vcs_pack_open_read(pack_path, old_fp, old_size, err) != 0) return 1;
		if (code_vcs_pack_read_pack_objects(old_fp, old_size, old_version, old_entries,
			nullptr, pack_objects, err) != 0)
		{
			fclose(old_fp);
			return 1;
		}
		if (fclose(old_fp) != 0)
		{
			err = "can not close pack: " + pack_path;
			return 1;
		}
		old_fp = nullptr;
		for (i = 0; i < pack_objects.size(); ++i) kept[pack_objects[i].oid] = 1;
		merged.swap(pack_objects);
		for (i = 0; i < oids.size(); ++i)
		{
			code_vcs_pack_new_object object;

			if (kept.find(oids[i]) != kept.end()) continue;//already packed: only the loose copy goes
			if (code_vcs_pack_read_loose_object(odb, oids[i], paths[i], object, err) != 0)
			{
				return 1;
			}
			merged.push_back(object);
			kept[oids[i]] = 1;
			++added;
		}
		packed = (unsigned long long)oids.size();
		objects = (unsigned long long)merged.size();
		if (added > 0)
		{
			if (code_vcs_pack_write_pack_temp(repo_dir, merged, tmp_pack, pack_bytes,
				entries, err) != 0) return 1;
			if (code_vcs_pack_write_index_temp(repo_dir, entries, tmp_idx, err) != 0)
			{
				remove(tmp_pack.c_str());
				return 1;
			}
			if (code_vcs_rename_replace(tmp_pack, pack_path) != 0)
			{
				err = "can not rename temporary pack to: " + pack_path;
				remove(tmp_pack.c_str());
				remove(tmp_idx.c_str());
				return 1;
			}
			if (code_vcs_rename_replace(tmp_idx, idx_path) != 0)
			{
				err = "can not rename temporary pack index to: " + idx_path;
				remove(tmp_idx.c_str());
				return 1;
			}
		}
		//the objects are covered by the verified/rewritten pack now: drop the loose copies and
		//then the empty fan directories (a directory that still holds an object stays)
		for (i = 0; i < paths.size(); ++i)
		{
			if (remove(paths[i].c_str()) != 0)
			{
				err = "can not remove loose object: " + paths[i];
				return 1;
			}
			++removed;
		}
		for (i = 0; i < fan_dirs.size(); ++i)
		{
			(void)code_vcs_pack_remove_dir(fan_dirs[i]);//fails while objects remain (ignored)
		}
		return 0;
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

	//vcs pack [--prune]: every loose object plus the objects of the existing single pack is
	//written into objects.pack + objects.pack.idx as version 3 records (real deflate payloads)
	//in one atomic-ish pass (older v1/v2 records are decoded and re-encoded, so the container
	//never mixes versions); --prune deletes the packed loose files and the now empty fan
	//directories
	int Ccode_vcs_pack::cmd_pack(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::string pack_path;
		std::string idx_path;
		std::vector<std::string> oids;
		std::vector<std::string> paths;
		std::vector<std::string> fan_dirs;
		std::vector<code_vcs_pack_entry> old_entries;
		std::vector<code_vcs_pack_entry> entries;
		std::vector<code_vcs_pack_new_object> objects;
		std::string err;
		std::string tmp_pack;
		std::string tmp_idx;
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
			unsigned long long old_size = 0;
			unsigned int old_version = 0;
			std::string verify_err;

			if (!code_vcs_file_exists(pack_path) || !code_vcs_file_exists(idx_path))
			{
				code_vcs_error("corrupt pack: index missing");
				return 1;
			}
			if (code_vcs_pack_verify_file(this->repo_dir, &old_entries, old_objects, old_version,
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
			if (code_vcs_pack_read_pack_objects(old_fp, old_size, old_version, old_entries,
				nullptr, objects, err) != 0)
			{
				fclose(old_fp);
				code_vcs_error("corrupt pack: " + err);
				return 1;
			}
			fclose(old_fp);
			has_old = true;
		}
		for (i = 0; i < oids.size(); ++i)
		{
			code_vcs_pack_new_object object;

			if (has_old && code_vcs_pack_entry_find(old_entries, oids[i])) continue;
			if (code_vcs_pack_read_loose_object(vcs.odb, oids[i], paths[i], object, err) != 0)
			{
				code_vcs_error(err);
				return 1;
			}
			objects.push_back(object);
		}
		if (code_vcs_pack_write_pack_temp(this->repo_dir, objects, tmp_pack, pack_bytes,
			entries, err) != 0)
		{
			code_vcs_error(err);
			return 1;
		}
		if (code_vcs_pack_write_index_temp(this->repo_dir, entries, tmp_idx, err) != 0)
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
		printf("vcs_pack=ok objects=%llu bytes=%llu path=%s\n",
			(unsigned long long)entries.size(), pack_bytes, pack_path.c_str());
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
		unsigned int version = 0;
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
		if (code_vcs_pack_verify_file(this->repo_dir, &entries, objects, version, err) != 0)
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
			unsigned long long stored_size = 0;
			int ret;

			if (code_vcs_pack_read_record(fp, pack_size, version, entries[i].offset, raw_oid,
				type, payload, stored_size, err) != 0)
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
			unsigned int version = 0;

			if (!code_vcs_file_exists(pack_path))
			{
				code_vcs_error("pack not found: " + pack_path);
				return 1;
			}
			if (code_vcs_pack_verify_file(this->repo_dir, nullptr, objects, version, err) != 0)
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

	//vcs repack [--dry-run]: rebuild objects.pack (version 3) + objects.pack.idx with only the
	//objects reachable from refs/HEAD/reflogs (Ccode_vcs_gc::collect_reachable is the same walk
	//gc uses). Reachable loose objects are packed and their loose copies removed, the
	//unreachable records of the old pack disappear, and unreachable loose files stay for gc.
	//The existing pair is verified first (a corrupt old pack aborts before any temporary file is
	//created), the old files are replaced only after the new pack + index are complete, and a
	//--dry-run writes nothing at all.
	int Ccode_vcs_pack::cmd_repack(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::string pack_path;
		std::string idx_path;
		std::string objects_dir;
		std::vector<std::string> oids;
		std::vector<std::string> paths;
		std::vector<std::string> fan_dirs;
		std::vector<code_vcs_pack_entry> old_entries;
		std::vector<code_vcs_pack_entry> entries;
		std::vector<code_vcs_pack_new_object> objects;
		std::map<std::string, char> reachable;
		std::map<std::string, char> available;
		std::map<std::string, char> kept;
		std::map<std::string, char>::const_iterator it;
		std::string err;
		std::string tmp_pack;
		std::string tmp_idx;
		unsigned long long old_objects = 0;
		unsigned long long dropped = 0;
		unsigned long long pack_bytes = 0;
		unsigned int old_version = 0;
		bool dry_run = false;
		bool has_pack = false;
		size_t i;

		for (i = 1; i < args.size(); ++i)
		{
			if (args[i] == "--dry-run")
			{
				dry_run = true;
			}
			else if (!args[i].empty() && args[i][0] == '-')
			{
				code_vcs_error("unknown option: " + args[i]);
				code_vcs_error("usage: repack [--dry-run]");
				return 1;
			}
			else
			{
				code_vcs_error("usage: repack [--dry-run]");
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
		objects_dir = code_vcs_join(this->repo_dir, "objects");
		if (code_vcs_dir_exists(objects_dir))
		{
			if (code_vcs_pack_list_loose(this->repo_dir, oids, paths, fan_dirs, err) != 0)
			{
				code_vcs_error(err);
				return 1;
			}
		}
		has_pack = code_vcs_file_exists(pack_path) || code_vcs_file_exists(idx_path);
		if (!has_pack && oids.empty())
		{
			code_vcs_error("no objects to repack");
			return 1;
		}
		if (has_pack)
		{
			std::string verify_err;

			if (!code_vcs_file_exists(pack_path))
			{
				code_vcs_error("corrupt pack: pack missing");
				return 1;
			}
			if (!code_vcs_file_exists(idx_path))
			{
				code_vcs_error("corrupt pack: index missing");
				return 1;
			}
			if (code_vcs_pack_verify_file(this->repo_dir, &old_entries, old_objects,
				old_version, verify_err) != 0)
			{
				code_vcs_error("corrupt pack: " + verify_err);
				return 1;
			}
		}
		if (vcs.gc.collect_reachable(reachable) != 0) return 1;
		if (has_pack)
		{
			FILE *old_fp = nullptr;
			unsigned long long old_size = 0;

			if (code_vcs_pack_open_read(pack_path, old_fp, old_size, err) != 0)
			{
				code_vcs_error(err);
				return 1;
			}
			if (code_vcs_pack_read_pack_objects(old_fp, old_size, old_version, old_entries,
				&reachable, objects, err) != 0)
			{
				fclose(old_fp);
				code_vcs_error("corrupt pack: " + err);
				return 1;
			}
			fclose(old_fp);
		}
		for (i = 0; i < objects.size(); ++i) kept[objects[i].oid] = 1;
		for (i = 0; i < oids.size(); ++i)
		{
			code_vcs_pack_new_object object;

			if (reachable.find(oids[i]) == reachable.end()) continue;
			if (kept.find(oids[i]) != kept.end()) continue;
			if (code_vcs_pack_read_loose_object(vcs.odb, oids[i], paths[i], object, err) != 0)
			{
				code_vcs_error(err);
				return 1;
			}
			objects.push_back(object);
		}
		for (i = 0; i < old_entries.size(); ++i) available[old_entries[i].oid] = 1;
		for (i = 0; i < oids.size(); ++i) available[oids[i]] = 1;
		dropped = 0;
		for (it = available.begin(); it != available.end(); ++it)
		{
			if (reachable.find(it->first) == reachable.end()) ++dropped;
		}
		if (dry_run)
		{
			printf("vcs_repack=ok objects=%llu dropped=%llu dry_run=1\n",
				(unsigned long long)objects.size(), dropped);
			return 0;
		}
		if (code_vcs_pack_write_pack_temp(this->repo_dir, objects, tmp_pack, pack_bytes,
			entries, err) != 0)
		{
			code_vcs_error(err);
			return 1;
		}
		if (code_vcs_pack_write_index_temp(this->repo_dir, entries, tmp_idx, err) != 0)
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
		for (i = 0; i < paths.size(); ++i)
		{
			if (reachable.find(oids[i]) == reachable.end()) continue;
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
		printf("vcs_repack=ok objects=%llu dropped=%llu bytes=%llu\n",
			(unsigned long long)entries.size(), dropped, pack_bytes);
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
