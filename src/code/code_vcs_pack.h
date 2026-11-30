#ifndef CODE_VCS_PACK_H
#define CODE_VCS_PACK_H

#include "object/object.h"
#include <stdio.h>
#include <string>
#include <vector>

//P121 self-developed pack container of the vcs engine (git-style idea, not git bytes).
//P123 version 2 stores every object payload as one zlib stored-block frame (real deflate
//compression is still reserved for a later round, so the frame is a valid zlib stream that
//consists of uncompressed stored blocks only):
//<repo>/.code/objects.pack (fixed name, one per repository; NOT objects/pack/pack-<sha>.pack):
//  offset 0   4B  magic "VSPK"
//  offset 4   u32 version = 2                       (little endian; 1 = legacy verbatim)
//  offset 8   u32 count = number of records        (little endian)
//  offset 12  record #0 .. #count-1, contiguous, no padding/alignment:
//             +0   1B  type: 1=blob, 2=tree, 3=commit, 4=tag
//             +1   32B raw SHA-256 object name (the oid bytes, not hex)
//             +33  u64 payload length P            (little endian, ORIGINAL payload size)
//             +41  one zlib stored-block stream that inflates to exactly P bytes:
//                    78 01 (zlib CMF/FLG, FLEVEL=0, no preset dictionary)
//                    ceil(P/65535) stored blocks, or one LEN=0 block when P is 0:
//                      BFINAL/BTYPE byte: 0x00 non-final / 0x01 final (BFINAL=1, BTYPE=00,
//                      all other bits zero)
//                      LEN u16 little endian, NLEN u16 little endian (= bitwise NOT of LEN)
//                      LEN payload bytes
//                    adler32(P) 4 bytes big endian
//                  stored size = 2 + blocks * 5 + P + 4
//             record size = 41 + stored size
//  trailer    32B SHA-256 over every preceding byte of the file
//  file size = 12 + sum(41 + stored size) + 32
//version 1 (legacy, P121/P122) keeps the same header/record layout but stores the P payload
//bytes verbatim; readers accept 1 and 2, writers only emit 2, and a "pack" over a legacy v1
//container rewrites every record as v2 (the container stays cumulative).
//<repo>/.code/objects.pack.idx:
//  offset 0   4B  magic "VSPI"
//  offset 4   u32 version = 1                       (little endian, independent of the pack version)
//  offset 8   u32 count = number of records        (little endian, must equal the pack count)
//  offset 12  count * 40B entries: 32B raw oid + u64 record offset (little endian), sorted by
//             oid ascending (strictly, exactly one entry per object); the record offset is the
//             absolute offset of the record type byte inside objects.pack; no trailer/checksum,
//             file size must be exactly 12 + 40 * count
//differences from a git pack: no "PACK" magic and no big endian version, fixed single pack name
//instead of a multi-pack directory, fixed 41 byte object header instead of git's variable
//type/size encoding, zlib stored blocks instead of real deflate and no delta objects/base
//chains, no per-object CRC32, no 256 way fan-out table, no bitmap or multi-pack index, object
//identity is SHA-256 (the engine oid) instead of git SHA-1, and the pack checksum lives in a
//SHA-256 trailer instead of git's trailing pack checksum/SHA-1.
//loose objects stay the primary store: every reader tries the loose file first and only then
//consults the pack (Ccode_vcs_odb::read_object/has_object fall back here).
#define CODE_VCS_PACK_MAGIC "VSPK"
#define CODE_VCS_PACK_INDEX_MAGIC "VSPI"
#define CODE_VCS_PACK_VERSION 2u//pack version written by "pack"/"repack"/"gc --pack"
#define CODE_VCS_PACK_VERSION_LEGACY 1u//P121/P122 verbatim payload, read only
#define CODE_VCS_PACK_INDEX_VERSION 1u//objects.pack.idx layout is the same for v1 and v2 packs
#define CODE_VCS_PACK_HEADER 12u//magic 4 + version u32 + count u32
#define CODE_VCS_PACK_INDEX_HEADER 12u//magic 4 + version u32 + count u32
#define CODE_VCS_PACK_RECORD_HEADER 41u//type 1 + raw oid 32 + payload length u64
#define CODE_VCS_PACK_TRAILER 32u//SHA-256 of all preceding pack bytes
#define CODE_VCS_PACK_INDEX_ENTRY 40u//raw oid 32 + record offset u64
#define CODE_VCS_PACK_MAX_OBJECTS 1048576u//one pack can hold at most this many objects
#define CODE_VCS_PACK_TYPE_BLOB 1u
#define CODE_VCS_PACK_TYPE_TREE 2u
#define CODE_VCS_PACK_TYPE_COMMIT 3u
#define CODE_VCS_PACK_TYPE_TAG 4u
#define CODE_VCS_PACK_ZLIB_CMF 0x78u//zlib CMF: CM=8 (deflate), CINFO=7 (32 KiB window)
#define CODE_VCS_PACK_ZLIB_FLG 0x01u//zlib FLG: FLEVEL=0, FDICT=0, FCHECK makes 0x7801 % 31 == 0
#define CODE_VCS_PACK_ZLIB_BLOCK_MAX 65535u//one stored block carries at most this many bytes
#define CODE_VCS_PACK_ZLIB_ADLER 4u//adler32(P) stored big endian after the last deflate block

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

	//Ccode_vcs_pack: pack/unpack/verify/repack worker of the vcs engine (P121/P123). Ccode_vcs
	//owns one instance and only delegates (cmd_pack/cmd_unpack/cmd_verify/cmd_repack); the
	//worker reads/writes files under <repo>/.code through the helpers published by sync_repo:
	//  - pack [--prune]: every loose object of .code/objects/<2 hex>/<62 hex> is written into
	//    the fixed name objects.pack + objects.pack.idx (sorted by oid, version 2 records);
	//    objects already present in a valid pack are kept (the single pack is cumulative and
	//    older v1 records are re-encoded as v2), --prune deletes the packed loose files and the
	//    empty fan directories afterwards; no packable object => "no objects to pack" (exit 1);
	//  - unpack [--prune]: every indexed object is re-validated (record layout, v1/v2 payload,
	//    oid, envelope SHA-256) and written back as .code/objects/<oid[0:2]>/<oid[2:]>; an
	//    existing loose file with different bytes is replaced, an identical one skipped;
	//    --prune deletes the pack and the index after every object was written;
	//  - verify [--pack]: without --pack every loose object's name is recomputed (SHA-256 of
	//    the raw object bytes); with --pack the pack header, the index count/order/offsets,
	//    every record (type, oid, payload length, v2 stored-block frame structure, LEN/NLEN,
	//    adler32 and decoded length, envelope SHA-256) and the trailer checksum are checked.
	//    Both the version 1 verbatim payload and the version 2 stored-block payload are
	//    accepted. A corrupt container is reported as "corrupt pack: <detail>" (exit 1).
	//  - repack [--dry-run]: the reachable object set of every ref/HEAD/reflog is computed
	//    through Ccode_vcs_gc::collect_reachable (same walk as gc) and the fixed name
	//    objects.pack + objects.pack.idx are rebuilt with only those objects (version 2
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
	//missing behavior: no real deflate compression (version 2 frames use stored blocks only, so
	//they validate as zlib but do not shrink the payload), no delta encoding, no multi pack or
	//incremental pack files, no pack age/grace period, no fsck of referenced-but-missing
	//objects, no fsck of packed refs, and the local remote transport still copies loose object
	//files only (run unpack before fetch/push/clone if the source repository was packed and
	//pruned).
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
	public://sub commands (wrapped by Ccode_vcs::cmd_pack/cmd_unpack/cmd_verify/cmd_repack)
		int cmd_pack(std::vector<std::string> &args, Ccode_vcs &vcs);//vcs pack [--prune]
		int cmd_unpack(std::vector<std::string> &args, Ccode_vcs &vcs);//vcs unpack [--prune]
		int cmd_verify(std::vector<std::string> &args, Ccode_vcs &vcs);//vcs verify [--pack]
		int cmd_repack(std::vector<std::string> &args, Ccode_vcs &vcs);//vcs repack [--dry-run]
	};
}

using namespace n_code_vcs;

#endif
