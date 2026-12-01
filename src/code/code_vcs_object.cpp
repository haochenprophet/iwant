#include "code_vcs_object.h"
#include "code_vcs.h"

#include <stdio.h>
#include <string.h>

#if WINDOWS_OS
#include <fcntl.h>//_O_BINARY of the binary stdout mode of cat-file -p
#include <io.h>//_setmode/_fileno
#endif

//Ccode_vcs_object (P138): object read/write command entry layer of the vcs engine, split
//out of Ccode_vcs. The three command bodies below are the pre-split Ccode_vcs bodies moved
//verbatim (only the member accesses became vcs.odb / vcs.refs / vcs.tree / vcs.cwd and the
//Ccode_vcs::find_repo call became vcs.find_repo()), so every printed line, stderr line and
//exit code stays byte identical; Ccode_vcs keeps a one line delegate per command.

namespace n_code_vcs {

Ccode_vcs_object::Ccode_vcs_object()
{
	this->my_init();
}

Ccode_vcs_object::~Ccode_vcs_object()
{
}

int Ccode_vcs_object::my_init(void *p)
{
	(void)p;
	this->name = "Ccode_vcs_object";
	this->alias = "code_vcs_object";
	return 0;
}

//vcs hash-object [-w] <file>: build the raw blob object bytes, print the sha256 and, with
//-w, store the object file in .code/objects. The repository is required only for -w, so a
//plain "hash-object <file>" outside a repository keeps working; error text, the frozen
//"vcs_hash=ok sha256=<oid> stored=0|1" line and the 0/1 exit code are the P108 ones.
int Ccode_vcs_object::cmd_hash_object(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	int write_object = 0;
	std::string file;
	std::vector<unsigned char> payload;
	std::vector<unsigned char> blob;
	std::string sha;
	size_t i;
	int ret;

	for (i = 1; i < args.size(); ++i)
	{
		const std::string &a = args[i];
		if (a == "-w" || a == "--write") write_object = 1;
		else if (!a.empty() && a[0] == '-')
		{
			code_vcs_error("unknown option: " + a);
			return 1;
		}
		else if (file.empty()) file = a;
		else
		{
			code_vcs_error("usage: hash-object [-w] <file>");
			return 1;
		}
	}
	if (file.empty())
	{
		code_vcs_error("usage: hash-object [-w] <file>");
		return 1;
	}
	ret = vcs.odb.read_file(file, payload, CODE_VCS_MAX_FILE);
	if (ret == 1)
	{
		code_vcs_error("file too large (max 64 MiB): " + file);
		return 1;
	}
	if (ret != 0)
	{
		code_vcs_error("can not read file: " + file);
		return 1;
	}
	if (vcs.odb.build_blob(payload, blob) != 0 || vcs.odb.hash_blob(blob, sha) != 0) return 1;
	if (write_object)
	{
		if (!vcs.find_repo())
		{
			code_vcs_error("not a repository (no .code directory from " + vcs.cwd + ")");
			return 1;
		}
		if (vcs.odb.store_object(sha, blob) != 0) return 1;
		printf("vcs_hash=ok sha256=%s stored=1\n", sha.c_str());
	}
	else
	{
		printf("vcs_hash=ok sha256=%s stored=0\n", sha.c_str());
	}
	return 0;
}

//vcs cat-file -t|-p <sha>: resolve the object name (full 64 hex name or a revision through
//the refs worker), read the raw object (loose object file first, pack fallback inside the
//odb) and print the type (-t) or stream the exact payload bytes to stdout (-p). -p keeps
//the payload binary on Windows through _setmode(_O_BINARY): the bytes and the
//"vcs_cat=ok type=<type> size=<n>" stderr line are frozen.
int Ccode_vcs_object::cmd_cat_file(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	const char *mode = nullptr;
	std::string rev;
	std::string sha;
	std::vector<unsigned char> blob;
	std::string type;
	unsigned long long payload_size = 0;
	size_t offset = 0;
	size_t i;

	for (i = 1; i < args.size(); ++i)
	{
		if (args[i] == "-t") mode = "t";
		else if (args[i] == "-p") mode = "p";
		else if (!args[i].empty() && args[i][0] == '-')
		{
			code_vcs_error("unknown option: " + args[i]);
			return 1;
		}
		else if (rev.empty()) rev = args[i];
		else
		{
			code_vcs_error("usage: cat-file -t|-p <sha>");
			return 1;
		}
	}
	if (!mode || rev.empty())
	{
		code_vcs_error("usage: cat-file -t|-p <sha>");
		return 1;
	}
	if (!vcs.find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + vcs.cwd + ")");
		return 1;
	}
	if (code_vcs_is_sha(rev))
	{
		sha = code_vcs_lower(rev);
	}
	else if (vcs.refs.resolve_rev(rev, sha) != 0)
	{
		code_vcs_error("unknown revision: " + rev);
		return 1;
	}
	if (vcs.odb.read_object(sha, blob) != 0) return 1;
	if (code_vcs_parse_header(blob, type, payload_size, offset) != 0)
	{
		code_vcs_error("corrupt object: " + sha);
		return 1;
	}
	if (0 == strcmp(mode, "t"))
	{
		printf("vcs_type=%s\n", type.c_str());
		return 0;
	}
#if WINDOWS_OS
	//payload is raw bytes: switch stdout to binary so '\n' is not translated to CRLF
	if (_setmode(_fileno(stdout), _O_BINARY) == -1)
	{
		code_vcs_error("can not set stdout to binary mode");
		return 1;
	}
#endif
	if (payload_size > 0)
	{
		if (fwrite(&blob[offset], 1, (size_t)payload_size, stdout) != (size_t)payload_size)
		{
			code_vcs_error("can not write object payload to stdout");
			return 1;
		}
	}
	if (fflush(stdout) != 0)
	{
		code_vcs_error("can not flush stdout");
		return 1;
	}
	fprintf(stderr, "vcs_cat=ok type=%s size=%llu\n", type.c_str(), payload_size);
	return 0;
}

//vcs write-tree: build the tree objects of the .code/index (nested directories become
//recursive tree objects) through the tree worker and print the frozen line
//"vcs_write_tree=ok tree=<oid> entries=<n>". No repository state is written here.
int Ccode_vcs_object::cmd_write_tree(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	std::string oid;
	size_t files = 0;

	if (args.size() != 1)
	{
		code_vcs_error("usage: write-tree");		return 1;
	}
	if (!vcs.find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + vcs.cwd + ")");
		return 1;
	}
	if (vcs.tree.write_index_tree(oid, files) != 0) return 1;
	printf("vcs_write_tree=ok tree=%s entries=%llu\n", oid.c_str(),
		(unsigned long long)files);
	return 0;
}

}

#ifndef CODE_VCS_OBJECT_TEST
#define CODE_VCS_OBJECT_TEST 0//1
#endif

#if CODE_VCS_OBJECT_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	return 0;
}
#endif
