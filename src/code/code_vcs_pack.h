#ifndef CODE_VCS_PACK_H
#define CODE_VCS_PACK_H

#include "object/object.h"
#include <stdio.h>
#include <string>
#include <vector>

//P121 self-developed pack container of the vcs engine (git-style idea, not git bytes).
//P124 version 3 stores every object payload as one real zlib stream (RFC1950 wrapper: 78 01
//stored blocks or 78 9C fixed Huffman, adler32). The writer compresses with fixed Huffman
//codes and greedy LZ77 (3..258 byte matches, 32 KiB distance window) and falls back to stored
//blocks when compression does not pay; the reader inflates stored, fixed and dynamic Huffman
//streams, so a payload compressed by zlib (fixed or dynamic) keeps working. The same v3
//encoder is exposed as Ccode_vcs_pack::deflate_zlib for the P127 reverse git export, where a
//git object file is exactly one zlib stream of the "<type> <size>\0<payload>" envelope:
//<repo>/.code/objects.pack (fixed name, one per repository; NOT objects/pack/pack-<sha>.pack):
//  offset 0   4B  magic "VSPK"
//  offset 4   u32 version = 3                       (little endian; 1/2 = legacy, read only)
//  offset 8   u32 count = number of records        (little endian)
//  offset 12  record #0 .. #count-1, contiguous, no padding/alignment:
//             +0   1B  type: 1=blob, 2=tree, 3=commit, 4=tag
//             +1   32B raw SHA-256 object name (the oid bytes, not hex)
//             +33  u64 payload length P            (little endian, ORIGINAL payload size)
//             +41  u64 compressed length C         (little endian, compressed frame bytes)
//             +49  C bytes: zlib stream that inflates to exactly P bytes:
//                    zlib header 78 01 (stored blocks) or 78 9C (fixed Huffman), CM=8,
//                    CINFO=7 (32 KiB window), FDICT=0, FCHECK valid mod 31
//                    one or more RFC1951 deflate blocks (BFINAL marks the last one)
//                    adler32(P) 4 bytes big endian after the stream is byte aligned
//                  C is not derivable from P (real compression), so v3 stores it explicitly
//             record size = 49 + C
//  trailer    32B SHA-256 over every preceding byte of the file
//  file size = 12 + sum(49 + C) + 32
//version 2 (P123, read only) keeps the 12 byte header/trailer but every record is 41 bytes
//(type 1 + raw oid 32 + u64 P) followed by one canonical zlib stored-block frame whose length
//is a pure function of P: stored(P) = 6 + P + 5 * blocks, blocks = P == 0 ? 1 : ceil(P/65535).
//version 1 (P121/P122, read only) keeps the same 41 byte record header but stores the P payload
//bytes verbatim. Readers accept 1, 2 and 3; writers only emit 3, and a "pack" over a legacy
//v1/v2 container decodes every record and rewrites it as v3 (the container stays cumulative).
//<repo>/.code/objects.pack.idx:
//  offset 0   4B  magic "VSPI"
//  offset 4   u32 version = 1                       (little endian, independent of the pack version)
//  offset 8   u32 count = number of records        (little endian, must equal the pack count)
//  offset 12  count * 40B entries: 32B raw oid + u64 record offset (little endian), sorted by
//             oid ascending (strictly, exactly one entry per object); the record offset is the
//             absolute offset of the record type byte inside objects.pack; no trailer/checksum,
//             file size must be exactly 12 + 40 * count
//differences from a git pack: no "PACK" magic and no big endian version, fixed single pack name
//instead of a multi-pack directory, fixed 49 byte record header instead of git's variable
//type/size encoding, one zlib stream per object with no delta objects/base chains, no
//per-object CRC32, no 256 way fan-out table, no bitmap or multi-pack index, object identity is
//SHA-256 (the engine oid) instead of git SHA-1, and the pack checksum lives in a SHA-256
//trailer instead of git's trailing pack checksum/SHA-1.
//loose objects stay the primary store: every reader tries the loose file first and only then
//consults the pack (Ccode_vcs_odb::read_object/has_object fall back here).
#define CODE_VCS_PACK_MAGIC "VSPK"
#define CODE_VCS_PACK_INDEX_MAGIC "VSPI"
#define CODE_VCS_PACK_VERSION 3u//pack version written by "pack"/"repack"/"gc --pack"
#define CODE_VCS_PACK_VERSION_STORED 2u//P123 stored-block zlib frames, read only
#define CODE_VCS_PACK_VERSION_LEGACY 1u//P121/P122 verbatim payload, read only
#define CODE_VCS_PACK_INDEX_VERSION 1u//objects.pack.idx layout is the same for v1/v2/v3 packs
#define CODE_VCS_PACK_HEADER 12u//magic 4 + version u32 + count u32
#define CODE_VCS_PACK_INDEX_HEADER 12u//magic 4 + version u32 + count u32
#define CODE_VCS_PACK_RECORD_HEADER 41u//v1/v2: type 1 + raw oid 32 + payload length u64
#define CODE_VCS_PACK_RECORD_HEADER_V3 49u//v3: v1/v2 header + compressed frame length u64
#define CODE_VCS_PACK_TRAILER 32u//SHA-256 of all preceding pack bytes
#define CODE_VCS_PACK_INDEX_ENTRY 40u//raw oid 32 + record offset u64
#define CODE_VCS_PACK_MAX_OBJECTS 1048576u//one pack can hold at most this many objects
#define CODE_VCS_PACK_TYPE_BLOB 1u
#define CODE_VCS_PACK_TYPE_TREE 2u
#define CODE_VCS_PACK_TYPE_COMMIT 3u
#define CODE_VCS_PACK_TYPE_TAG 4u
#define CODE_VCS_PACK_ZLIB_CMF 0x78u//zlib CMF: CM=8 (deflate), CINFO=7 (32 KiB window)
#define CODE_VCS_PACK_ZLIB_FLG 0x01u//stored: FLEVEL=0, FDICT=0, FCHECK makes 0x7801 % 31 == 0
#define CODE_VCS_PACK_ZLIB_FLG_DEFLATE 0x9Cu//fixed Huffman: FLEVEL=2, FDICT=0, 0x789C % 31 == 0
#define CODE_VCS_PACK_ZLIB_BLOCK_MAX 65535u//one stored block carries at most this many bytes
#define CODE_VCS_PACK_ZLIB_ADLER 4u//adler32(P) stored big endian after the last deflate block
#define CODE_VCS_PACK_DEFLATE_WINDOW 32768u//RFC1951 LZ77 maximum backwards distance
#define CODE_VCS_PACK_DEFLATE_MIN_MATCH 3u//RFC1951 minimum match length
#define CODE_VCS_PACK_DEFLATE_MAX_MATCH 258u//RFC1951 maximum match length
#define CODE_VCS_PACK_INFLATE_MAX_OUTPUT ((unsigned long long)(1024 * 1024 * 1024))//P126: one stream cap
#define CODE_VCS_PACK_INFLATE_MAX_RATIO 13108ull//RFC1951 stored block worst case: 65535 bytes / 5 header bytes

namespace n_code_vcs {

	class Ccode_vcs;//command object, forward declared for the sub command entry points

	//one parsed objects.pack.idx entry (oid is 64 lowercase hex, offset points at the record type)
	struct code_vcs_pack_entry
	{
		std::string oid;
		unsigned long long offset;
	};

	//record type byte <-> object type name ("blob"/"tree"/"commit"/"tag")
	bool code_vcs_pack_type_name(unsigned int type, std::string &name);
	int code_vcs_pack_type_value(const std::string &name, unsigned int &type);

	//read side of the pack used by the loose-first object store fallback (P121):
	//the raw object bytes "<type> <size>\0<payload>" of one packed object, 0 ok / 1 not found
	//or unreadable. The oid is verified against the index and the record; the envelope hash
	//is not re-checked here (verify owns the integrity check).
	int code_vcs_pack_read_object(const std::string &repo_dir, const std::string &oid,
		std::vector<unsigned char> &blob);
	//true when the pack index of the repository lists the object (used by has_object, so a
	//repository whose loose copies were pruned still resolves refs/checkout/log/gc walks)
	bool code_vcs_pack_has_object(const std::string &repo_dir, const std::string &oid);

	//P136: fold the loose object store of an explicit repository directory into its existing
	//objects.pack + objects.pack.idx (the push transport calls this on the remote .code after
	//it has written the pushed objects and refs; the local repository is never touched):
	//  - a directory with neither pack file is not an error and is left untouched, so a push
	//    never creates a remote pack (returns 0 with packed/objects/removed = 0);
	//  - a half pair (only one of pack/idx), an unreadable or corrupt pair is an error with
	//    the human readable detail in `err`; the old pair is fully verified first, so it is
	//    never overwritten by a partially read container;
	//  - the rewritten v3 pack is the union of the verified old records and every loose
	//    object, written through same directory temporary files and renamed over the pair
	//    (pack first, index second - the same order as pack/repack); a merge that adds no
	//    record only drops the loose duplicates and leaves the pack byte identical;
	//  - after both renames every folded loose object file is removed and the empty fan
	//    directories are deleted (a non empty directory is kept);
	//  - packed = number of loose object files folded by this call (the remote loose files
	//    before the merge, including the loose copies of objects the old pack already held),
	//    objects = record count of the rewritten pack, removed = loose files actually deleted.
	//A failure after the first rename leaves a new pack with the old index (the documented
	//two-rename window of the pack writer); anything else leaves the old pair + loose files
	//in place. The function carries no cross-process lock, like the pack/repack commands.
	int code_vcs_pack_merge_repo(const std::string &repo_dir, unsigned long long &packed,
		unsigned long long &objects, unsigned long long &removed, std::string &err);

	//Ccode_vcs_pack: pack/unpack/verify/repack worker of the vcs engine (P121/P123/P124).
	//Ccode_vcs owns one instance and only delegates (cmd_pack/cmd_unpack/cmd_verify/cmd_repack);
	//the worker reads/writes files under <repo>/.code through the helpers published by sync_repo:
	//  - pack [--prune]: every loose object of .code/objects/<2 hex>/<62 hex> is written into
	//    the fixed name objects.pack + objects.pack.idx (sorted by oid, version 3 records with
	//    real deflate payloads); objects already present in a valid pack are kept (the single
	//    pack is cumulative and older v1/v2 records are decoded and re-encoded as v3); --prune
	//    deletes the packed loose files and the empty fan directories afterwards; no packable
	//    object => "no objects to pack" (exit 1);
	//  - unpack [--prune]: every indexed object is re-validated (record layout, v1/v2/v3 payload,
	//    oid, envelope SHA-256) and written back as .code/objects/<oid[0:2]>/<oid[2:]>; an
	//    existing loose file with different bytes is replaced, an identical one skipped;
	//    --prune deletes the pack and the index after every object was written;
	//  - verify [--pack]: without --pack every loose object's name is recomputed (SHA-256 of
	//    the raw object bytes); with --pack the pack header, the index count/order/offsets,
	//    every record (type, oid, payload length, frame structure, inflate result, adler32,
	//    envelope SHA-256) and the trailer checksum are checked. Version 1 (verbatim payload),
	//    version 2 (canonical stored-block zlib frame) and version 3 (real deflate: stored,
	//    fixed Huffman or dynamic Huffman block) are accepted. A corrupt container is reported
	//    as "corrupt pack: <detail>" (exit 1);
	//  - repack [--dry-run]: the reachable object set of every ref/HEAD/reflog is computed
	//    through Ccode_vcs_gc::collect_reachable (same walk as gc) and the fixed name
	//    objects.pack + objects.pack.idx are rebuilt with only those objects (version 3
	//    records): unreachable records of the old pack disappear, reachable loose objects are
	//    packed and their loose copies are removed, unreachable loose files stay for gc.
	//    "objects=N dropped=M [bytes=B]" counts the written records, the pre-existing object
	//    names that were not reachable (and therefore not written), and the new pack size.
	//    --dry-run writes nothing; no pack and no loose object => exit 1; a corrupt old pack
	//    is rejected before any temporary file is created (the old pair is never overwritten).
	//The worker writes the pack + index through same directory temporary files and rename; the
	//two files are renamed one after the other (pack first), so a failure between the two
	//renames is reported but not rolled back (a pack/index pair is only consistent after both
	//renames).
	//missing behavior: no delta encoding, no multi pack or incremental pack files, no pack
	//age/grace period, no fsck of referenced-but-missing objects, no fsck of packed refs, no
	//gzip/RFC1952 wrapper (a packed payload is always a zlib/RFC1950 stream), and no
	//incremental append to an existing pack: the remote push transport folds loose objects
	//into the remote pack by rewriting the whole cumulative container (P136), while fetch/
	//clone decode a remote pack into loose objects instead of transporting the container.
	class Ccode_vcs_pack : public Object
	{
	public:
		std::string cwd;//process working directory, published by Ccode_vcs
		std::string repo_root;//work tree that holds .code, published by Ccode_vcs
		std::string repo_dir;//<repo_root>/.code, published by Ccode_vcs
	public:
		Ccode_vcs_pack();
		~Ccode_vcs_pack();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ccode_vcs_pack); }
	public:
		std::string pack_path() const;//<repo>/.code/objects.pack
		std::string index_path() const;//<repo>/.code/objects.pack.idx
	public://P126: reusable RFC1950 decoder of the translation layer (Ccode_vcs_gitpack)
		//inflate exactly one complete zlib stream held in `in`: the whole input has to be
		//consumed (a git pack entry is cut at the next object offset), the header, the block
		//structure (stored/fixed/dynamic Huffman) and the adler32 trailer are validated and
		//the decoded bytes are stored in `out`; `err` carries the human readable detail and
		//the return value is 0 ok / 1 error. Unlike the container reader the decoded size is
		//not known in advance, so the output is bounded by the RFC1951 worst case expansion of
		//the input capped at CODE_VCS_PACK_INFLATE_MAX_OUTPUT bytes; the caller checks the
		//size it expects from its own framing (the git pack object header).
		int inflate_zlib(const std::string &in, std::string &out, std::string &err);
		//P127: encode one zlib (RFC1950) stream for the reverse git export (a git object file
		//is a zlib stream of "<type> <size>\0<payload>"): the v3 encoder below is reused, so
		//the stream is fixed Huffman deflate (with the canonical stored frame when that is
		//smaller), its adler32 trailer is valid and any standard zlib reader can inflate it.
		//`in` is one object envelope (bounded by CODE_VCS_MAX_FILE); 0 ok / 1 error with the
		//human readable detail in `err`.
		int deflate_zlib(const std::string &in, std::string &out, std::string &err);
	public://sub commands (wrapped by Ccode_vcs::cmd_pack/cmd_unpack/cmd_verify/cmd_repack)
		int cmd_pack(std::vector<std::string> &args, Ccode_vcs &vcs);//vcs pack [--prune]
		int cmd_unpack(std::vector<std::string> &args, Ccode_vcs &vcs);//vcs unpack [--prune]
		int cmd_verify(std::vector<std::string> &args, Ccode_vcs &vcs);//vcs verify [--pack]
		int cmd_repack(std::vector<std::string> &args, Ccode_vcs &vcs);//vcs repack [--dry-run]
	};
}

using namespace n_code_vcs;

#endif
