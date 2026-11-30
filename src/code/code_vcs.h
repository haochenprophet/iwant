#ifndef CODE_VCS_H
#define CODE_VCS_H

#include "object/object.h"
#include <map>
#include <string>
#include <vector>

namespace n_code_vcs {

	//Ccode_vcs: content-addressed object store engine (git-like, Round 1 minimal subset).
	//repository layout:
	//  <repo>/.code/objects/<sha[0:2]>/<sha[2:]>  object raw bytes "<type> <size>\0<payload>"
	//  <repo>/.code/refs/heads/<name>             ref file, text sha256 (64 lowercase hex)
	//  <repo>/.code/HEAD                          "ref: refs/heads/master\n"
	//  <repo>/.code/index                         text lines "<sha256> <path>"
	//differences from git (Round 1, prototype to be re-reviewed against git semantics):
	//  - object is stored uncompressed (no zlib), so it is not git object compatible;
	//  - object id is SHA-256 (git uses SHA-1 by default), 64 hex chars;
	//  - only blob objects, no tree/commit/tag; no add/commit; index is a flat text file
	//    (not git index v2 with stat cache), refs are plain files (no reflog, no lock file).
	//design assumptions: header is exactly "blob <decimal size>\\0" + payload bytes;
	//single file limit 64 MiB; all hashing via CfileHash::sha256_hex on a temporary file.
	class Ccode_vcs : public Object
	{
	public:
		std::string cwd;//process working directory, normalized
		std::string repo_root;//work tree that holds .code, empty when not found
		std::string repo_dir;//<repo_root>/.code
	public:
		Ccode_vcs();
		~Ccode_vcs();
		int my_init(void *p = nullptr);
		int run(std::vector<std::string> &args);//sub command dispatcher: 0 ok / 1 fail
		size_t my_size() { return sizeof(Ccode_vcs); }
	public://sub commands
		int cmd_init(std::vector<std::string> &args);
		int cmd_hash_object(std::vector<std::string> &args);
		int cmd_cat_file(std::vector<std::string> &args);
		int cmd_rev_parse(std::vector<std::string> &args);
		int cmd_status(std::vector<std::string> &args);
		int cmd_help();
	public://repository and ref helpers
		bool find_repo();//search cwd and its parents for a .code directory
		std::string object_path(const std::string &sha) const;
		int resolve_rev(const std::string &rev, std::string &sha);
	public://object helpers
		int read_file(const std::string &path, std::vector<unsigned char> &out, size_t max_size);
		int read_text(const std::string &path, std::string &text, size_t max_size);
		int build_blob(const std::vector<unsigned char> &payload, std::vector<unsigned char> &blob);
		int hash_blob(const std::vector<unsigned char> &blob, std::string &sha);
		int hash_file_blob(const std::string &path, std::string &sha);
		int store_object(const std::string &sha, const std::vector<unsigned char> &blob);
		int read_object(const std::string &sha, std::vector<unsigned char> &blob);
	public://status helpers
		int load_index(std::map<std::string, std::string> &index);
		int walk_status(const std::string &dir, const std::string &rel, int depth,
			std::map<std::string, std::string> &index, std::map<std::string, std::string> &hits,
			int &untracked, int &modified);
	};
}

using namespace n_code_vcs;

#endif
