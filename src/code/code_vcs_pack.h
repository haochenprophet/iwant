#ifndef CODE_VCS_PACK_H
#define CODE_VCS_PACK_H

#include "object/object.h"
#include <stdio.h>
#include <string>
#include <vector>

//P121 self-developed pack container of the vcs engine (git-style idea, not git bytes).
//<repo>/.code/objects.pack (fixed name, one per repository; NOT objects/pack/pack-<sha>.pack):
//  offset 0   4B  magic "VSPK"
//  offset 4   u32 version = 1                       (little endian)
//  offset 8   u32 count = number of records        (little endian)
//  offset 12  record #0 .. #count-1, contiguous, no padding/alignment:
//             +0   1B  type: 1=blob, 2=tree, 3=commit, 4=tag
//             +1   32B raw SHA-256 object name (the oid bytes, not hex)
//             +33  u64 payload length P            (little endian)
//             +41  P bytes payload, stored verbatim (no zlib, no delta)
//             record size = 41 + P
//  trailer    32B SHA-256 over every preceding byte of the file
//  file size = 12 + sum(41 + P) + 32
//<repo>/.code/objects.pack.idx:
//  offset 0   4B  magic "VSPI"
//  offset 4   u32 version = 1                       (little endian)
//  offset 8   u32 count = number of records        (little endian, must equal the pack count)
//  offset 12  count * 40B entries: 32B raw oid + u64 record offset (little endian), sorted by
//             oid ascending (strictly, exactly one entry per object); the record offset is the
//             absolute offset of the record type byte inside objects.pack; no trailer/checksum,
//             file size must be exactly 12 + 40 * count
//differences from a git pack: no "PACK" magic and no big endian version, fixed single pack name
//instead of a multi-pack directory, fixed 41 byte object header instead of git's variable
//type/size encoding, payload is never compressed (zlib/delta reserved for a later round), no
//delta objects/base chains, no per-object CRC32, no 256 way fan-out table, no bitmap or
//multi-pack index, object identity is SHA-256 (the engine oid) instead of git SHA-1, and the
//pack checksum lives in a SHA-256 trailer instead of git's trailing pack checksum/SHA-1.
//loose objects stay the primary store: every reader tries the loose file first and only then
//consults the pack (Ccode_vcs_odb::read_object/has_object fall back here).
#define CODE_VCS_PACK_MAGIC "VSPK"
#define CODE_VCS_PACK_INDEX_MAGIC "VSPI"
#define CODE_VCS_PACK_VERSION 1u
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

	//Ccode_vcs_pack: pack/unpack/verify worker of the vcs engine (P121). Ccode_vcs owns one
	//instance and only delegates (cmd_pack/cmd_unpack/cmd_verify); the worker reads/writes
	//files under <repo>/.code through the helpers published by sync_repo:
	//  - pack [--prune]: every loose object of .code/objects/<2 hex>/<62 hex> is written into
	//    the fixed name objects.pack + objects.pack.idx (sorted by oid in the index); objects
	//    already present in a valid pack are kept (the single pack is cumulative, so a second
	//    pack never silently drops objects), --prune deletes the packed loose files and the
	//    empty fan directories afterwards; no packable object => "no objects to pack" (exit 1);
	//  - unpack [--prune]: every indexed object is re-validated (record layout, oid, envelope
	//    SHA-256) and written back as .code/objects/<oid[0:2]>/<oid[2:]>; an existing loose
	//    file with different bytes is replaced, an identical one skipped; --prune deletes the
	//    pack and the index after every object was written;
	//  - verify [--pack]: without --pack every loose object's name is recomputed (SHA-256 of
	//    the raw object bytes); with --pack the pack header, the index count/order/offsets,
	//    every record (type, oid, payload length, envelope SHA-256) and the trailer checksum
	//    are checked. A corrupt container is reported as "corrupt pack: <detail>" (exit 1).
	//The worker writes the pack + index through same directory temporary files and rename; the
	//two files are renamed one after the other, so a failure between the two renames is
	//reported but not rolled back (a pack/index pair is only consistent after both renames).
	//missing behavior: no zlib/delta encoding (payloads are stored verbatim), no multi pack or
	//incremental pack files, no pack age/grace period, no fsck of referenced-but-missing
	//objects, no packed object pruning (gc only walks/deletes loose files), and the local
	//remote transport still copies loose object files only (run unpack before fetch/push/clone
	//if the source repository was packed and pruned).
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
	public://sub commands (wrapped by Ccode_vcs::cmd_pack/cmd_unpack/cmd_verify)
		int cmd_pack(std::vector<std::string> &args, Ccode_vcs &vcs);//vcs pack [--prune]
		int cmd_unpack(std::vector<std::string> &args, Ccode_vcs &vcs);//vcs unpack [--prune]
		int cmd_verify(std::vector<std::string> &args, Ccode_vcs &vcs);//vcs verify [--pack]
	};
}

using namespace n_code_vcs;

#endif
