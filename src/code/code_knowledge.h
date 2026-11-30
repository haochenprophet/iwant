#ifndef CODE_KNOWLEDGE_H
#define CODE_KNOWLEDGE_H

#include "object/object.h"
#include <map>
#include <set>
#include <string>
#include <vector>

namespace n_code_knowledge {

	//KDB: code knowledge base text format (line based, no external libs)
	//  language cpp
	//  version cpp17
	//  keyword int
	//  operator + 12 left
	class CcodeKnowledge : public Object
	{
	public:
		std::string language;
		std::string version;
		std::set<std::string> keywords;
		std::map<std::string, int> op_prec;
		std::map<std::string, char> op_assoc;
	public:
		CcodeKnowledge();
		~CcodeKnowledge();
		int my_init(void *p = nullptr);
		int load(char *path);
		int is_keyword(const char *word);
		int precedence(const char *op);
		int summary();
		size_t my_size() { return sizeof(CcodeKnowledge); }
	};
}

using namespace n_code_knowledge;

#endif
