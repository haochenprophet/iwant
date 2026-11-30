#include "code_selfgen.h"
#include "code_proc.h"
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sys/stat.h>

#if WINDOWS_OS
#include <direct.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

CcodeSelfGen::CcodeSelfGen()
{
	this->my_init();
}

CcodeSelfGen::~CcodeSelfGen()
{
}

int CcodeSelfGen::my_init(void *p)
{
	this->name = "CcodeSelfGen";
	this->alias = "code_selfgen";
	this->generated = 0;
	this->compiled = 0;
	return 0;
}

int CcodeSelfGen::exists(const char *path)
{
	std::ifstream in(path);
	if (in.is_open()) { in.close(); return 1; }
	return 0;
}

int CcodeSelfGen::make_dir(const char *dir)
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

int CcodeSelfGen::load_words(char *path)
{
	std::ifstream in;
	char line[1024];

	if (nullptr == path) return -1;
	in.open(path);
	if (!in.is_open())
	{
		printf("Error:can not open the word list:%s\n", path);
		return -1;
	}
	while (in.getline(line, sizeof(line)))
	{
		char *p = line;
		char *cmd;
		char *arg;
		while (*p == ' ' || *p == '\t' || *p == '\r') p++;
		if ((unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF) p += 3;
		while (*p == ' ' || *p == '\t' || *p == '\r') p++;
		if ('\0' == *p || '#' == *p) continue;
		cmd = p;
		while (*p && *p != ' ' && *p != '\t' && *p != '\r') p++;
		if (*p) { *p = '\0'; p++; }
		while (*p == ' ' || *p == '\t' || *p == '\r') p++;
		arg = p;
		while (*p && *p != ' ' && *p != '\t' && *p != '\r') p++;
		*p = '\0';
		if (0 == strcmp(cmd, "word") && '\0' != arg[0]) this->words.push_back(std::string(arg));
	}
	in.close();
	if (this->words.empty())
	{
		printf("Error:word list is empty:%s\n", path);
		return -1;
	}
	return (int)this->words.size();
}

int CcodeSelfGen::gen_one(const std::string &word)
{
	std::string base = this->out_dir + "/code_" + word;
	std::string h_path = base + ".h";
	std::string cpp_path = base + ".cpp";
	std::string up = word;
	std::string h_text;
	std::string cpp_text;
	std::ofstream h;
	std::ofstream cpp;
	size_t i;

	for (i = 0; i < up.size(); ++i) up[i] = (char)toupper((unsigned char)up[i]);
	h_text = "#ifndef CODE_" + up + "_H\n#define CODE_" + up + "_H\n\n#include \"object/object.h\"\n\n"
		"namespace n_code_" + word + " {\n\n\tclass Ccode_" + word + " : public Object\n\t{\n\tpublic:\n"
		"\t\tCcode_" + word + "();\n\t\t~Ccode_" + word + "();\n\t\tint my_init(void *p = nullptr);\n"
		"\t\tsize_t my_size() { return sizeof(Ccode_" + word + "); }\n\t};\n}\n\n"
		"using namespace n_code_" + word + ";\n\n#endif\n";
	cpp_text = "#include \"code_" + word + ".h\"\n\n"
		"int Ccode_" + word + "::my_init(void *p)\n{\n\tthis->name = \"Ccode_" + word + "\";\n"
		"\tthis->alias = \"code_" + word + "\";\n\treturn 0;\n}\n\n"
		"Ccode_" + word + "::Ccode_" + word + "()\n{\n\tthis->my_init();\n}\n\n"
		"Ccode_" + word + "::~Ccode_" + word + "()\n{\n}\n\n"
		"#ifndef CODE_" + up + "_TEST\n#define CODE_" + up + "_TEST 0//1\n#endif\n\n"
		"#if CODE_" + up + "_TEST\nint main(int argc, char *argv[])\n{\n\treturn 0;\n}\n#endif\n";
	h.open(h_path.c_str());
	if (!h.is_open())
	{
		printf("Error:can not create the file:%s\n", h_path.c_str());
		return -1;
	}
	h << h_text;
	h.close();
	cpp.open(cpp_path.c_str());
	if (!cpp.is_open())
	{
		printf("Error:can not create the file:%s\n", cpp_path.c_str());
		return -1;
	}
	cpp << cpp_text;
	cpp.close();
	if (!h || !cpp) return -1;
	++this->generated;
	printf("selfhost_generated=%s.h/%s.cpp\n", base.c_str(), base.c_str());
	return 0;
}

int CcodeSelfGen::compile_one(const std::string &word)
{
	char cmd[4096];
	char log_path[1024];
	std::string obj = this->out_dir + "/code_" + word + ".o";
	std::string cpp = this->out_dir + "/code_" + word + ".cpp";
	const char *cc = getenv("CODE_CC");
	const char *inc = getenv("CODE_INC");
	int code = -1;
	int timed = 0;
	int ret;

	if (!cc || '\0' == cc[0]) cc = "zig c++";
	snprintf(log_path, sizeof(log_path), "%s/code_selfgen_%s.log", this->out_dir.c_str(), word.c_str());
	snprintf(cmd, sizeof(cmd), "%s -std=c++11 -c %s -o %s %s", cc, inc ? inc : "", obj.c_str(), cpp.c_str());
	ret = CcodeProc::run(cmd, log_path, 30000, &code, &timed);
	if (0 == ret && 0 == code)
	{
		++this->compiled;
		printf("selfhost_compiled=%s\n", word.c_str());
		std::remove(obj.c_str());
		std::remove(log_path);
		return 0;
	}
	printf("selfhost_compile_fail=%s exit=%d timed=%d log=%s\n", word.c_str(), code, timed, log_path);
	return -1;
}

int CcodeSelfGen::gen_all(char *dir)
{
	size_t i;
	int failures = 0;

	if (nullptr == dir || '\0' == dir[0]) return -1;
	this->out_dir = dir;
	if (0 != this->make_dir(dir)) return -1;
	for (i = 0; i < this->words.size(); ++i)
	{
		if (0 != this->gen_one(this->words[i])) ++failures;
	}
	for (i = 0; i < this->words.size(); ++i)
	{
		if (0 == this->exists((this->out_dir + "/code_" + this->words[i] + ".cpp").c_str()))
		{
			printf("selfhost_missing=%s\n", this->words[i].c_str());
			++failures;
			continue;
		}
		if (0 != this->compile_one(this->words[i])) ++failures;
	}
	this->run_stats();
	return failures > 0 ? 1 : 0;
}

int CcodeSelfGen::run_stats()
{
	printf("selfhost_words=%u generated=%d compiled=%d out_dir=%s\n",
		(unsigned int)this->words.size(), this->generated, this->compiled, this->out_dir.c_str());
	return 0;
}

#ifndef CODE_SELFGEN_TEST
#define CODE_SELFGEN_TEST 0//1
#endif

#if CODE_SELFGEN_TEST
int main(int argc, char *argv[])
{
	CcodeSelfGen g;

	if (argc < 3) return -1;
	if (g.load_words(argv[1]) < 0) return -1;
	return g.gen_all(argv[2]);
}
#endif
