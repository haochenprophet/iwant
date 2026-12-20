#include "code_actiongen.h"
#include "code_proc.h"
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <climits>
#include <fstream>
#include <set>
#include <sys/stat.h>

#if WINDOWS_OS
#include <direct.h>
#endif

//CODEX_HELP -> uppercase word used in the CODE_<WORD>_HELP macro name.
static std::string code_upper_word(const std::string &word)
{
	std::string up = word;

	for (size_t k = 0; k < up.size(); ++k) up[k] = (char)toupper((unsigned char)up[k]);
	return up;
}

CcodeActionGen::CcodeActionGen()
{
	this->my_init();
}

CcodeActionGen::~CcodeActionGen()
{
}

int CcodeActionGen::my_init(void *p)
{
	this->name = "CcodeActionGen";
	this->alias = "code_actiongen";
	this->generated = 0;
	return 0;
}

int CcodeActionGen::exists(const char *path)
{
	struct stat st;

	if (nullptr == path || '\0' == path[0]) return 0;
	if (0 == stat(path, &st)) return 1;
	return 0;
}

int CcodeActionGen::make_dir(const char *dir)
{
	if (nullptr == dir || '\0' == dir[0]) return -1;
	if (this->exists(dir)) return 0;
#if WINDOWS_OS
	if (0 != _mkdir(dir))
#else
	if (0 != mkdir(dir, 0755))
#endif
	{
		printf("Error:can not create the directory:%s\n", dir);
		return -1;
	}
	return 0;
}

int CcodeActionGen::load_spec(char *path)
{
	std::ifstream in;
	char line[2048];

	if (nullptr == path) return -1;
	in.open(path);
	if (!in.is_open())
	{
		printf("Error:can not open the action spec:%s\n", path);
		return -1;
	}
	while (in.getline(line, sizeof(line)))
	{
		char *p = line;
		char *q;
		CodeActionSpec spec;
		std::string help;

		while (*p == ' ' || *p == '\t' || *p == '\r') p++;
		if ((unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF) p += 3;
		while (*p == ' ' || *p == '\t' || *p == '\r') p++;
		if ('\0' == *p || '#' == *p) continue;
		if (0 != strncmp(p, "action", 6)) continue;
		p += 6;
		while (*p == ' ' || *p == '\t') p++;
		q = p;
		while (*p && *p != ' ' && *p != '\t') p++;
		if ('\0' == *p) { printf("actiongen-error: missing word\n"); continue; }
		*p++ = '\0';
		spec.word = q;
		while (*p == ' ' || *p == '\t') p++;
		if (0 != strncmp(p, "BIT", 3)) { printf("actiongen-error: missing BIT for %s\n", spec.word.c_str()); continue; }
		{
			char *endp = nullptr;
			long bit;

			errno = 0;
			bit = strtol(p + 3, &endp, 10);
			if (endp == p + 3 || errno == ERANGE || bit < 0 || bit > 63 ||
				!(*endp == ' ' || *endp == '\t' || *endp == '\0' || *endp == '\r'))
			{
				printf("actiongen-error: invalid bit for %s\n", spec.word.c_str());
				spec.bit = -1;
			}
			else spec.bit = (int)bit;
		}
		while (*p && *p != ' ' && *p != '\t') p++;
		while (*p == ' ' || *p == '\t') p++;
		help = p;
		while (!help.empty() && (help[help.size() - 1] == '\r' || help[help.size() - 1] == ' ' || help[help.size() - 1] == '\t')) help.erase(help.size() - 1);
		if (help.size() >= 2 && help[0] == '"' && help[help.size() - 1] == '"') help = help.substr(1, help.size() - 2);
		spec.help = help;
		this->actions.push_back(spec);
	}
	in.close();
	if (this->actions.empty())
	{
		printf("Error:action spec is empty:%s\n", path);
		return -1;
	}
	return (int)this->actions.size();
}

int CcodeActionGen::validate()
{
	std::set<std::string> words;
	std::set<int> bits;
	size_t i;
	int errors = 0;

	for (i = 0; i < this->actions.size(); ++i)
	{
		CodeActionSpec &a = this->actions[i];
		if (a.word.empty()) { printf("actiongen-error: empty action word\n"); ++errors; continue; }
		if (a.bit < 0 || a.bit > 63) { printf("actiongen-error: bit out of range for %s: %d\n", a.word.c_str(), a.bit); ++errors; }
		if (a.help.empty()) { printf("actiongen-error: empty help for %s\n", a.word.c_str()); ++errors; }
		if (!words.insert(a.word).second) { printf("actiongen-error: duplicate action word:%s\n", a.word.c_str()); ++errors; }
		if (!bits.insert(a.bit).second) { printf("actiongen-error: duplicate bit:%d\n", a.bit); ++errors; }
	}
	return errors;
}

int CcodeActionGen::gen_header(char *path)
{
	std::ofstream out;
	size_t i;

	out.open(path);
	if (!out.is_open()) { printf("Error:can not create the file:%s\n", path); return -1; }
	out << "#ifndef CODE_ACTION_GEN_H\n#define CODE_ACTION_GEN_H\n\n"
		<< "#include \"bit/bits_def.h\"\n#include \"action/action_type.h\"\n\n"
		<< "enum class CodeActionGen : unsigned long long\n{\n\tnone = 0,\n";
	for (i = 0; i < this->actions.size(); ++i)
		out << "\t" << this->actions[i].word << " = BIT" << this->actions[i].bit << ",\n";
	out << "};\n\n#endif\n";
	out.close();
	if (!out) return -1;
	++this->generated;
	printf("actiongen_generated=%s\n", path);
	return 0;
}

int CcodeActionGen::gen_table(char *path)
{
	std::ofstream out;
	size_t i;
	std::string up;

	out.open(path);
	if (!out.is_open()) { printf("Error:can not create the file:%s\n", path); return -1; }
	out << "#ifndef CODE_ACTION_GEN_I\n#define CODE_ACTION_GEN_I\n\n"
		<< "#include \"code_action_gen.h\"\n\n";
	for (i = 0; i < this->actions.size(); ++i)
	{
		up = this->actions[i].word;
		for (size_t k = 0; k < up.size(); ++k) up[k] = (char)toupper((unsigned char)up[k]);
		out << "#define CODE_ACTION_GEN_" << up << "_HELP \"" << this->actions[i].help << "\"\n";
	}
	out << "\nAction code_action_gen[] = {\n";
	for (i = 0; i < this->actions.size(); ++i)
	{
		up = this->actions[i].word;
		for (size_t k = 0; k < up.size(); ++k) up[k] = (char)toupper((unsigned char)up[k]);
		out << "\t{ 0, (ACTION_T)CodeActionGen::" << this->actions[i].word << ", EatcionRelation::equal, nullptr, "
			<< "(char *)\"" << this->actions[i].word << "\", (char *)CODE_ACTION_GEN_" << up << "_HELP },\n";
	}
	out << "\n\t{ 0,0,EatcionRelation::none,nullptr,nullptr,nullptr },\n};\n\n"
		<< "#define CODE_ACTION_GEN_COUNT (sizeof(code_action_gen) / sizeof(Action))\n\n#endif\n";
	out.close();
	if (!out) return -1;
	++this->generated;
	printf("actiongen_generated=%s\n", path);
	return 0;
}

int CcodeActionGen::gen_check(char *path)
{
	std::ofstream out;
	size_t n = this->actions.size() + 1;

	out.open(path);
	if (!out.is_open()) { printf("Error:can not create the file:%s\n", path); return -1; }
	out << "#include \"code_action_gen.i\"\n\nint main()\n{\n"
		<< "\tif (CODE_ACTION_GEN_COUNT != " << n << ") return 1;\n"
		<< "\tif (nullptr != code_action_gen[" << (n - 1) << "].name) return 2;\n"
		<< "\tif (nullptr == code_action_gen[0].name) return 3;\n"
		<< "\treturn 0;\n}\n";
	out.close();
	if (!out) return -1;
	++this->generated;
	printf("actiongen_generated=%s\n", path);
	return 0;
}

int CcodeActionGen::compile_check(char *path)
{
	char cmd[4096];
	char log_path[1024];
	std::string obj = this->out_dir + "/code_action_check.o";
	const char *cc = getenv("CODE_CC");
	const char *inc = getenv("CODE_INC");
	int code = -1;
	int timed = 0;
	int ret;

	if (!cc || '\0' == cc[0]) cc = "zig c++";
	snprintf(log_path, sizeof(log_path), "%s/code_action_check.log", this->out_dir.c_str());
	snprintf(cmd, sizeof(cmd), "%s -std=c++11 -c %s -o %s %s", cc, inc ? inc : "", obj.c_str(), path);
	ret = CcodeProc::run(cmd, log_path, 30000, &code, &timed);
	if (0 == ret && 0 == code)
	{
		printf("actiongen_compiled=ok\n");
		std::remove(obj.c_str());
		std::remove(log_path);
		return 0;
	}
	printf("actiongen_compile_fail exit=%d timed=%d log=%s\n", code, timed, log_path);
	return -1;
}

int CcodeActionGen::gen_all(char *dir)
{
	std::string h_path;
	std::string i_path;
	std::string c_path;
	int failures;

	if (nullptr == dir || '\0' == dir[0]) return -1;
	this->out_dir = dir;
	failures = this->validate();
	if (failures > 0)
	{
		this->run_stats();
		return 1;
	}
	if (0 != this->make_dir(dir)) return -1;
	h_path = this->out_dir + "/code_action_gen.h";
	i_path = this->out_dir + "/code_action_gen.i";
	c_path = this->out_dir + "/code_action_check.cpp";
	if (0 != this->gen_header((char *)h_path.c_str())) ++failures;
	if (0 != this->gen_table((char *)i_path.c_str())) ++failures;
	if (0 != this->gen_check((char *)c_path.c_str())) ++failures;
	if (0 == failures) failures += (0 != this->compile_check((char *)c_path.c_str()));
	this->run_stats();
	return failures > 0 ? 1 : 0;
}

int CcodeActionGen::gen_compat(char *dir)
{
	std::ofstream out;
	std::string path;
	size_t i;

	if (nullptr == dir || '\0' == dir[0]) return -1;
	this->out_dir = dir;
	if (this->validate() > 0) return 1;
	if (0 != this->make_dir(dir)) return -1;
	path = this->out_dir + "/code_action_gen_compat.i";
	out.open(path.c_str());
	if (!out.is_open()) { printf("Error:can not create the file:%s\n", path.c_str()); return -1; }
	out << "#ifndef CODE_ACTION_GEN_COMPAT_I\n#define CODE_ACTION_GEN_COMPAT_I\n\n"
		<< "/* generated by CcodeActionGen compat mode; do not edit */\n"
		<< "/* CODE_*_HELP strings come from code_action.h, never from this file */\n"
		<< "#include \"code_action.h\"\n\n";
	for (i = 0; i < this->actions.size(); ++i)
	{
		out << "static_assert((ACTION_T)CodeAtcion::" << this->actions[i].word
			<< " == (ACTION_T)BIT" << this->actions[i].bit << ", \"action bit mismatch: "
			<< this->actions[i].word << "\");\n";
	}
	out << "\nAction code_action[] = {\n";
	for (i = 0; i < this->actions.size(); ++i)
	{
		out << "\t{ 0, (ACTION_T)CodeAtcion::" << this->actions[i].word << ", EatcionRelation::equal, nullptr, "
			<< "(char *)\"" << this->actions[i].word << "\", (char *)CODE_" << code_upper_word(this->actions[i].word)
			<< "_HELP },\n";
	}
	out << "\n\t{ 0,0,EatcionRelation::none,nullptr,nullptr,nullptr },\n};\n\n"
		<< "#define CODE_ACTION_COUNT (sizeof(code_action) / sizeof(Action))\n\n#endif\n";
	out.close();
	if (!out) return -1;
	printf("actiongen_compat=%s actions=%u\n", path.c_str(), (unsigned int)this->actions.size());
	return 0;
}

int CcodeActionGen::run_stats()
{
	printf("actiongen_actions=%u generated=%d out_dir=%s\n",
		(unsigned int)this->actions.size(), this->generated, this->out_dir.c_str());
	return 0;
}

#ifndef CODE_ACTIONGEN_TEST
#define CODE_ACTIONGEN_TEST 0//1
#endif

#if CODE_ACTIONGEN_TEST
int main(int argc, char *argv[])
{
	CcodeActionGen g;

	if (argc < 3) return -1;
	if (g.load_spec(argv[1]) < 0) return -1;
	return g.gen_all(argv[2]);
}
#endif
