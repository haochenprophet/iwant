// Error-audit & optimization campaign (O1+): regression tests for defects and
// hardening fixes discovered by static analysis and adversarial review.
#include "tree.h"
#include "tree_db.h"
#include "tree_payload.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

#if WINDOWS_OS
#include <io.h>
#include <process.h>
#else
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

using namespace n_tree_db;
using namespace n_tree_payload;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const char *name)
{
	if (ok)
	{
		++g_pass;
	}
	else
	{
		++g_fail;
		std::printf("FAIL: %s\n", name);
	}
}

static bool write_file(const std::string &path, const std::string &text)
{
	std::FILE *fp = std::fopen(path.c_str(), "wb");

	if (fp == nullptr) return false;
	{
		bool ok = text.empty() || std::fwrite(text.data(), 1, text.size(), fp) == text.size();

		if (std::fclose(fp) != 0) ok = false;
		return ok;
	}
}

static bool read_file(const std::string &path, std::string &out)
{
	std::FILE *fp = std::fopen(path.c_str(), "rb");
	char buf[4096];
	size_t n;

	out.clear();
	if (fp == nullptr) return false;
	while ((n = std::fread(buf, 1, sizeof(buf), fp)) > 0) out.append(buf, n);
	{
		bool ok = std::ferror(fp) == 0;

		if (std::fclose(fp) != 0) ok = false;
		return ok;
	}
}

static bool path_exists(const std::string &path)
{
#if WINDOWS_OS
	return _access(path.c_str(), 0) == 0;
#else
	struct stat st;

	return lstat(path.c_str(), &st) == 0;
#endif
}

static bool is_symlink(const std::string &path)
{
#if WINDOWS_OS
	(void)path;
	return false;
#else
	struct stat st;

	return lstat(path.c_str(), &st) == 0 && S_ISLNK(st.st_mode);
#endif
}

static std::string temp_path_for(const std::string &path, int attempt)
{
	char suffix[64];

#if WINDOWS_OS
	std::snprintf(suffix, sizeof(suffix), ".tmp.%llu.%d",
		(unsigned long long)(unsigned int)_getpid(), attempt);
#else
	std::snprintf(suffix, sizeof(suffix), ".tmp.%llu.%d",
		(unsigned long long)(unsigned int)getpid(), attempt);
#endif
	return path + suffix;
}

static bool make_temp_dir(std::string &dir)
{
#if WINDOWS_OS
	(void)dir;
	return false;
#else
	char tmpl[] = "/tmp/iwant_tree_robust_XXXXXX";
	char *made = mkdtemp(tmpl);

	if (made == nullptr) return false;
	dir = made;
	return true;
#endif
}

static void remove_db_files(const std::string &path)
{
	int i;

	std::remove(path.c_str());
	std::remove((path + ".tmp").c_str());
	for (i = 0; i < 4; ++i) std::remove(temp_path_for(path, i).c_str());
}

static void test_db_atomic_temp()
{
	std::string dir;

	if (!make_temp_dir(dir))
	{
		std::printf("robustness: cannot create temp dir (skipping fs tests)\n");
		return;
	}
	{
		const std::string path = dir + "/db.dat";
		const std::string victim = dir + "/victim.dat";
		const std::string legacy_tmp = path + ".tmp";
		const std::string cand0 = temp_path_for(path, 0);
		const std::string cand1 = temp_path_for(path, 1);
		Ctree_db db;
		long long r = db.add_root(7, "root");
		std::string err = "sentinel";
		std::string got;

		db.add_child(r, 8, "child");
		remove_db_files(path);
		std::remove(victim.c_str());
		check(write_file(victim, "victim-data"), "db temp: write victim");
		// Legacy "<path>.tmp" symlink must never be followed or clobbered.
		check(symlink(victim.c_str(), legacy_tmp.c_str()) == 0, "db temp: symlink legacy tmp");
		check(db.save_file(path, &err) && err.empty(), "db temp: save with legacy symlink");
		check(read_file(victim, got) && got == "victim-data", "db temp: legacy symlink victim intact");
		check(is_symlink(legacy_tmp), "db temp: legacy symlink not clobbered");
		{
			Ctree_db loaded;

			check(loaded.load_file(path, &err) && loaded.size() == 2,
				"db temp: roundtrip with legacy symlink");
		}
		remove_db_files(path);
		std::remove(victim.c_str());
		std::remove(legacy_tmp.c_str());

		// A pre-existing candidate name (or symlink) must be skipped via O_EXCL.
		check(write_file(victim, "victim2"), "db temp: write victim2");
		check(symlink(victim.c_str(), cand0.c_str()) == 0, "db temp: symlink candidate0");
		check(db.save_file(path, &err) && err.empty(), "db temp: save skips EEXIST candidate");
		check(read_file(victim, got) && got == "victim2", "db temp: candidate victim intact");
		check(is_symlink(cand0), "db temp: candidate symlink not clobbered");
		check(!path_exists(cand1), "db temp: renamed temp cleaned");
		{
			Ctree_db loaded;

			check(loaded.load_file(path, &err) && loaded.size() == 2,
				"db temp: roundtrip after EEXIST skip");
		}
		remove_db_files(path);
		std::remove(victim.c_str());
		std::remove(cand0.c_str());

		// A legacy regular "<path>.tmp" file is left untouched as well.
		check(write_file(legacy_tmp, "legacy-file"), "db temp: write legacy regular tmp");
		check(db.save_file(path, &err) && err.empty(), "db temp: save with legacy regular tmp");
		check(read_file(legacy_tmp, got) && got == "legacy-file", "db temp: legacy regular tmp intact");
		remove_db_files(path);
		std::remove(legacy_tmp.c_str());

		// Error path: missing directory fails cleanly and leaves no temp.
		err = "sentinel";
		check(!db.save_file(dir + "/missing_dir/db.dat", &err) && !err.empty(),
			"db temp: missing directory fails with error");
		check(!path_exists(temp_path_for(dir + "/missing_dir/db.dat", 0)),
			"db temp: missing directory leaves no temp");
		// Normal save leaves no temp candidates behind.
		check(db.save_file(path, &err) && err.empty(), "db temp: normal save");
		check(!path_exists(temp_path_for(path, 0)) && !path_exists(path + ".tmp"),
			"db temp: normal save leaves no temp files");
		remove_db_files(path);
	}
	rmdir(dir.c_str());
}

static void test_float_udata_codec()
{
	float vals[4];

	vals[0] = 1.0f;
	vals[1] = -0.0f;
	vals[2] = std::numeric_limits<float>::infinity();
	vals[3] = std::numeric_limits<float>::quiet_NaN();
	for (int i = 0; i < 4; ++i)
	{
		Udata u;
		tree_payload p;
		tree_payload dec;
		std::string tag;
		std::string text;
		std::string err;

		u = Udata();
		u.type = UdataType::float_f;
		u.data.f = vals[i];
		u.len = 1;
		p = tree_payload::make_udata(u);
		check(tree_payload_codec::encode(p, tag, text, &err) && tag == "udata.float",
			"float udata: encode");
		check(tree_payload_codec::decode(tag, text, dec, nullptr, &err) && dec == p,
			"float udata: decode roundtrip");
	}
	{
		const char *tokens[5] = { "1:00000000", "1:80000000", "1:3f800000", "1:7f800000", "1:7fc00000" };
		for (int i = 0; i < 5; ++i)
		{
			tree_payload p;
			std::string err;

			check(tree_payload_codec::decode("udata.float", tokens[i], p, nullptr, &err) &&
				p.is_udata() && p.udata_type() == UdataType::float_f,
				"float udata: known token bits");
		}
	}
}

static void test_codec_header_strictness()
{
	Ctree tree;
	std::string text;

	tree.new_root(tree_payload::make_int(1), "n");
	Ctree_codec::encode_v2(tree, text);
	{
		std::string doubled = "tree-codec/2\n" + text;
		Ctree out;
		std::string err;

		check(!Ctree_codec::decode_v2(doubled, out, &err) && out.empty() && !err.empty(),
			"codec: duplicated header rejected atomically");
	}
	{
		Ctree out;
		std::string err;

		check(Ctree_codec::decode_v2("tree-codec/2\r\nroots 0\r\n", out, &err) &&
			out.empty(), "codec: CRLF v2 empty forest accepted");
	}
}

int main()
{
	test_db_atomic_temp();
	test_float_udata_codec();
	test_codec_header_strictness();
	std::printf("TREE_ROBUSTNESS pass=%d fail=%d\n", g_pass, g_fail);
	return (g_fail == 0) ? 0 : 1;
}
