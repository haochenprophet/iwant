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

	//one index entry as read from a binary DIRC index or from the text L1 index
	struct code_vcs_index_entry
	{
		std::string path;//'/'-separated path, relative to the repository root
		std::string oid;//40 (sha1) or 64 (sha256) lowercase hex object name
		unsigned int mode;//git file mode, e.g. 0100644 / 0100755 / 0120000 / 0160000
		unsigned int stage;//0..3 merge stage taken from the flags field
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
	//40 or 64 hex chars; text entries have no stat data, so mode=0100644 and stage=0.
	//write side (save_binary_index): DIRC version 2, ordered by (path, stage), all
	//stat fields zero except mode, path length clamped to 0x0fff, object name width
	//taken from the entry oids (20 sha1 / 32 sha256) and the trailer hashed with the
	//same function. A zeroed stat cache is accepted by git; it only costs a refresh.
	//missing behavior: no version 4, no split index (link/sdir extensions), no
	//extended flags on write, no checkout/stat-cache semantics; only entries are
	//read or written.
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
