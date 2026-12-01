#ifndef CODE_VCS_INDEX_H
#define CODE_VCS_INDEX_H

#include "object/object.h"
#include "code_vcs_odb.h"
#include <stdio.h>
#include <string>
#include <vector>

#define CODE_VCS_INDEX_MAX_FILE ((size_t)(256*1024*1024))//whole index file limit
#define CODE_VCS_INDEX_MAX_PATH 4096//one index path limit
#define CODE_VCS_INDEX_HEADER 12//"DIRC" + u32 version + u32 entry count
#define CODE_VCS_INDEX_STAT 40//v2/v3 ctime/mtime/dev/ino/mode/uid/gid/size, each u32
#define CODE_VCS_INDEX_FLAGS 2//u16 flags after the object name
#define CODE_VCS_INDEX_EXT_FLAGS 2//v3 u16 extended flags, only when flags bit 0x4000 is set
#define CODE_VCS_INDEX_FLAG_EXTENDED 0x4000//"extended flags follow" flag bit
#define CODE_VCS_INDEX_NAME_MASK 0x0fff//12-bit path length in flags; 0x0fff means "scan to NUL"
#define CODE_VCS_INDEX_SHA1_SIZE 20//sha1 repository object name / trailer width
#define CODE_VCS_INDEX_SHA256_SIZE 32//sha256 repository object name / trailer width
#define CODE_VCS_INDEX_ALIGN 8//entries are padded with NUL to a multiple of 8 bytes

namespace n_code_vcs {

	//P144: the ten u32 stat cache words of a DIRC v2 entry as one value: ctime sec/nsec,
	//mtime sec/nsec, dev, ino, uid, gid, size (the mode word between ino and uid stays in
	//code_vcs_index_entry::mode). The default all zero block is the P128 stat cache that
	//git accepts (it only costs one index refresh); the real values are the ones a git
	//stat refresh records for the work tree file (see "export-git --worktree").
	struct code_vcs_index_stat
	{
		unsigned int ctime_sec;//stat word 0: status change time, seconds
		unsigned int ctime_nsec;//stat word 1: status change time, nanoseconds
		unsigned int mtime_sec;//stat word 2: modification time, seconds
		unsigned int mtime_nsec;//stat word 3: modification time, nanoseconds
		unsigned int dev;//stat word 4: device number (0 on Windows, like git)
		unsigned int ino;//stat word 5: inode number (0 on Windows, like git)
		unsigned int uid;//stat word 7: owner id (0 on Windows, like git)
		unsigned int gid;//stat word 8: group id (0 on Windows, like git)
		unsigned int size;//stat word 9: file size, u32 truncation like git's index v2
		code_vcs_index_stat();//P144: every word zero (the legacy zeroed stat cache)
	};

	//one index entry as read from a binary DIRC index or from the text L1 index
	struct code_vcs_index_entry
	{
		std::string path;//'/'-separated path, relative to the repository root
		std::string oid;//40 (sha1) or 64 (sha256) lowercase hex object name
		unsigned int mode;//git file mode, e.g. 0100644 / 0100755 / 0120000 / 0160000
		unsigned int stage;//0..3 merge stage taken from the flags field
		code_vcs_index_stat stat;//P144: DIRC v2 stat cache words, zero unless the writer
			//was given real work tree stat values by "export-git --worktree"
		code_vcs_index_entry();//P144: mode/stage zero and the stat cache zeroed
	};

	//Ccode_vcs_index: read/write side of the git index of the vcs engine.
	//binary layout (git "DIRC" index, versions 2 and 3):
	//  12 byte header "DIRC" + u32 be version + u32 be entry count;
	//  per entry: 40 byte stat block (ctime/mtime/dev/ino/mode/uid/gid/size, u32 be),
	//  object name (20 bytes sha1 / 32 bytes sha256), u16 be flags, [v3 only] u16 be
	//  extended flags when flags bit 0x4000 is set, then the path name + NUL padded
	//  to a multiple of 8 bytes from the entry start; after the entries come optional
	//  extensions ("<4 byte signature><u32 be size><payload>", signatures starting
	//  with an uppercase letter may be skipped, lowercase ones are required), then a
	//  trailer holding the SHA-1 (20 byte) or SHA-256 (32 byte) checksum of all bytes
	//  before it. version 4 (prefix compressed paths) is reported as unsupported.
	//text layout (native .code/index): one "<sha> <path>" line per entry, the sha is
	//40 or 64 hex chars; text entries have no stat data, so stage=0 and the reader
	//synthesizes the mode: 0160000 for the P146 gitlink placeholder object name (P148,
	//so ls-files --stage agrees with a DIRC 160000 entry), 0100644 for every other line.
	//write side (save_binary_index): DIRC version 2, ordered by (path, stage), the
	//P144 stat cache words taken from code_vcs_index_entry::stat (a default zeroed
	//block, or real work tree values for "export-git --worktree"), path length clamped
	//to 0x0fff, object name width taken from the entry oids (20 sha1 / 32 sha256) and
	//the trailer hashed with the same function. A zeroed stat cache is accepted by git;
	//it only costs a refresh, while matching real stat lets git skip the rehash.
	//missing behavior: no version 4, no split index (link/sdir extensions), no
	//extended flags on write, no checkout/stat-cache semantics; only entries are
	//read or written (the stat cache is read as bytes but not published back).
	class Ccode_vcs_index : public Object
	{
	public:
		std::string cwd;//process working directory, used for error text only
		std::string repo_root;//work tree that holds .git or .code, published by Ccode_vcs
		std::string repo_dir;//<repo_root>/.code, published by Ccode_vcs
	public:
		Ccode_vcs_index();
		~Ccode_vcs_index();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ccode_vcs_index); }
	public:
		std::string default_index_path();//existing <repo_root>/.git/index, else <repo_root>/.code/index
		int read_index(const std::string &path, std::vector<code_vcs_index_entry> &entries,
			std::string &source);//0 ok / 1 fail; source is "git" (DIRC) or "text" (text L1)
		int read_binary_index(const std::vector<unsigned char> &data,
			std::vector<code_vcs_index_entry> &entries);//parse a "DIRC" buffer, oid width autodetect
		int read_text_index(const std::vector<unsigned char> &data,
			std::vector<code_vcs_index_entry> &entries);//parse the native text L1 buffer
		int read_file(const std::string &path, std::vector<unsigned char> &data, size_t max_size);
		int build_binary_index(const std::vector<code_vcs_index_entry> &entries,
			std::vector<unsigned char> &data);//serialize a DIRC version 2 buffer (incl. trailer)
		int save_binary_index(const std::string &path,
			const std::vector<code_vcs_index_entry> &entries);//atomic .lock write of build_binary_index
	};
}

using namespace n_code_vcs;

#endif
