#include "code_knowledge.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

CcodeKnowledge::CcodeKnowledge()
{
	this->my_init();
}

CcodeKnowledge::~CcodeKnowledge()
{
}

int CcodeKnowledge::my_init(void *p)
{
	this->name = "CcodeKnowledge";
	this->alias = "code_knowledge";
	return 0;
}

int CcodeKnowledge::load(char *path)
{
	std::ifstream in;
	char line[1024];

	if (!path) return -1;
	in.open(path);
	if (!in.is_open())
	{
		printf("Error:can not open the knowledge file:%s\n", path);
		return -1;
	}
	while (in.getline(line, sizeof(line)))
	{
		char *p = line;
		char *cmd;
		char *arg1;
		char *arg2;
		char *arg3;

		while (*p == ' ' || *p == '\t' || *p == '\r') p++;
		if ((unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF) p += 3;
		while (*p == ' ' || *p == '\t' || *p == '\r') p++;
		if (*p == '\0' || *p == '#') continue;
		cmd = p;
		while (*p && *p != ' ' && *p != '\t' && *p != '\r') p++;
		if (*p) { *p = '\0'; p++; }
		while (*p == ' ' || *p == '\t' || *p == '\r') p++;
		arg1 = p;
		while (*p && *p != ' ' && *p != '\t' && *p != '\r') p++;
		if (*p) { *p = '\0'; p++; }
		while (*p == ' ' || *p == '\t' || *p == '\r') p++;
		arg2 = p;
		while (*p && *p != ' ' && *p != '\t' && *p != '\r') p++;
		if (*p) { *p = '\0'; p++; }
		arg3 = p;

		if (0 == strcmp(cmd, "language")) this->language = arg1;
		else if (0 == strcmp(cmd, "version")) this->version = arg1;
		else if (0 == strcmp(cmd, "keyword")) this->keywords.insert(arg1);
		else if (0 == strcmp(cmd, "operator"))
		{
			this->op_prec[arg1] = atoi(arg2);
			this->op_assoc[arg1] = (0 == strcmp(arg3, "right")) ? 'r' : 'l';
		}
	}
	in.close();
	if (this->keywords.empty() && this->op_prec.empty()) return -1;
	return 0;
}

int CcodeKnowledge::is_keyword(const char *word)
{
	if (nullptr == word) return 0;
	return this->keywords.find(word) != this->keywords.end();
}

int CcodeKnowledge::precedence(const char *op)
{
	std::map<std::string, int>::iterator it;

	if (nullptr == op) return 0;
	it = this->op_prec.find(op);
	if (it == this->op_prec.end()) return 0;
	return it->second;
}

int CcodeKnowledge::summary()
{
	printf("knowledge lang=%s version=%s keywords=%u operators=%u\n",
		this->language.empty() ? "?" : this->language.c_str(),
		this->version.empty() ? "?" : this->version.c_str(),
		(unsigned int)this->keywords.size(),
		(unsigned int)this->op_prec.size());
	return 0;
}

#ifndef CODE_KNOWLEDGE_TEST
#define CODE_KNOWLEDGE_TEST 0//1
#endif

#if CODE_KNOWLEDGE_TEST
int main(int argc, char *argv[])
{
	CcodeKnowledge k;

	if (argc < 2) return -1;
	if (0 != k.load(argv[1])) return -1;
	k.summary();
	return 0;
}
#endif
