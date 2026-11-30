#ifndef CODE_VCS_ODB_H
#define CODE_VCS_ODB_H

#include "object/object.h"
#include <map>
#include <stdio.h>
#include <string>
#include <vector>

#define CODE_VCS_MAX_FILE ((size_t)(64*1024*1024))//single object/file limit
#define CODE_VCS_MAX_PATH 4096
#define CODE_VCS_MAX_DEPTH 128
#define CODE_VCS_MAX_HEADER 64
#define CODE_VCS_MAX_REF 4096
#define CODE_VCS_MAX_DATE 253402300799LL//9999-12-31T23:59:59Z
#define CODE_VCS_BINARY_SCAN 8000//NUL inside the first bytes means binary

namespace n_code_vcs {

	//commit identity/time; the same value is written to author and committer lines
	struct code_vcs_ident
	{
		std::string name;
		std::string email;
		long long date;//unix seconds
		std::string tz;//"+0800"
	};

	//parsed commit object payload (only the fields log/show need)
	struct code_vcs_commit
	{
		std::string oid;
		std::string tree;
		std::vector<std::string> parents;
		std::string author_name;
		std::string author_email;
		long long author_date;
		std::string subject;//first message line, no trailing CR/LF
	};

	//one payload side split into lines; newline records whether the payload ends with '\n'
	struct code_vcs_text_lines
	{
		std::vector<std::string> lines;
		bool newline;
	};

	//low-level storage helpers shared by the odb, the refs and the command layer:
	//path/fs/text, buffered file io, hex object names and commit identity fields
	bool code_vcs_is_sep(char c);
	std::string code_vcs_normalize(const std::string &path);
	bool code_vcs_is_abs(const std::string &path);
	std::string code_vcs_join(const std::string &a, const std::string &b);
	std::string code_vcs_native_path(const std::string &root, const std::string &rel);
	std::string code_vcs_parent(const std::string &path);
	std::string code_vcs_get_cwd();
	bool code_vcs_dir_exists(const std::string &path);
	bool code_vcs_file_exists(const std::string &path);
	bool code_vcs_link_exists(const std::string &path);
	int code_vcs_make_dirs(const std::string &path);
	void code_vcs_trim(std::string &s);
	std::string code_vcs_lower(const std::string &s);
	bool code_vcs_is_sha(const std::string &s);
	bool code_vcs_parse_count(const std::string &s, long long &value);
	void code_vcs_error(const std::string &msg);
	void code_vcs_warn(const std::string &msg);
	int code_vcs_write_stream(FILE *fp, const void *data, size_t size);
	int code_vcs_write_file(const std::string &path, const void *data, size_t size);
	int code_vcs_sync_stream(FILE *fp);
	int code_vcs_rename_replace(const std::string &from, const std::string &to);
	int code_vcs_write_file_locked(const std::string &path, const std::string &data);
	int code_vcs_open_temp(const std::string &dir, const char *prefix, std::string &path, FILE **out);
	int code_vcs_parse_header(const std::vector<unsigned char> &blob, std::string &type,
		unsigned long long &payload_size, size_t &offset);
	int code_vcs_list_dir(const std::string &dir, std::vector<std::string> &names,
		std::vector<int> &is_dir);
	bool code_vcs_hex_to_bytes(const std::string &hex, std::vector<unsigned char> &bytes);
	std::string code_vcs_bytes_to_hex(const unsigned char *data, size_t size);
	void code_vcs_split_lines(const std::vector<unsigned char> &data, std::vector<std::string> &lines);
	bool code_vcs_payload_binary(const std::vector<unsigned char> &data);
	void code_vcs_split_text_lines(const std::vector<unsigned char> &data,
		code_vcs_text_lines &text);
	std::string code_vcs_first_line(const std::string &text);
	void code_vcs_strip_trailing_newlines(std::string &text);
	bool code_vcs_parse_date_text(const std::string &text, long long &date, std::string &tz);
	std::string code_vcs_ident_text(const code_vcs_ident &ident);
	bool code_vcs_is_valid_ident_text(const std::string &text);
	bool code_vcs_parse_author_arg(const std::string &text, std::string &name,
		std::string &email);

	//Ccode_vcs_odb: content-addressed object store (git-like) of the vcs engine.
	//layout: <repo>/.code/objects/<sha[0:2]>/<sha[2:]> holding "<type> <size>\0<payload>";
	//the object name is SHA-256 over those raw bytes, so the same name means the same bytes.
	//missing behavior: packfiles, zlib storage, fsck and executable-bit modes are not
	//implemented here; the bytes are stored raw and only sha256 object identity is kept.
	class Ccode_vcs_odb : public Object
	{
	public:
		std::string repo_dir;//<repo_root>/.code, published by Ccode_vcs
		std::string cwd;//process working directory, error text only
	public:
		Ccode_vcs_odb();
		~Ccode_vcs_odb();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ccode_vcs_odb); }
	public:
		std::string object_path(const std::string &sha) const;
		bool has_object(const std::string &sha) const;
		int read_file(const std::string &path, std::vector<unsigned char> &out, size_t max_size);
		int read_text(const std::string &path, std::string &text, size_t max_size);
		int build_object(const std::string &type, const std::vector<unsigned char> &payload,
			std::vector<unsigned char> &object);
		int build_blob(const std::vector<unsigned char> &payload, std::vector<unsigned char> &blob);
		int hash_blob(const std::vector<unsigned char> &blob, std::string &sha);
		int hash_file_blob(const std::string &path, std::string &sha);
		int write_object(const std::string &type, const std::vector<unsigned char> &payload,
			std::string &oid);
		int store_object(const std::string &sha, const std::vector<unsigned char> &blob);
		int read_object(const std::string &sha, std::vector<unsigned char> &blob);
		int read_object_any(const std::string &oid, std::string &type,
			std::vector<unsigned char> &payload);
		int read_blob_payload(const std::string &oid, std::vector<unsigned char> &payload);
		int parse_commit(const std::string &oid, const std::vector<unsigned char> &payload,
			code_vcs_commit &commit);
		int flatten_tree(const std::string &tree_oid, const std::string &prefix,
			std::map<std::string, std::string> &files, int depth);
		int read_commit_files(const std::string &commit_oid,
			std::map<std::string, std::string> &files);
		int build_commit_payload(const std::string &tree, const std::vector<std::string> &parents,
			const code_vcs_ident &ident, const std::string &message,
			std::vector<unsigned char> &payload);
	};
}

using namespace n_code_vcs;

#endif
