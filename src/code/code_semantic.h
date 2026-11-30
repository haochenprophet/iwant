#ifndef CODE_SEMANTIC_H
#define CODE_SEMANTIC_H

#include "code_lexer.h"
#include <map>
#include <string>
#include <vector>

namespace n_code_semantic {

	//CcodeSemantic: two-pass semantic checks on the C-like token stream.
	//Pass1: collect declarations (type word + identifier).
	//Pass2: resolve uses / duplicates / simple type mismatches.
	class CcodeSemantic : public Object
	{
	public:
		CcodeKnowledge knowledge;
		CcodeLexer lexer;
		std::vector<CodeToken> tokens;
		std::map<std::string, std::string> symbols;//name -> type
		std::map<std::string, int> fn_arity;//function name -> param count
		std::map<std::string, int> error_counts;//diagnostic code -> count
		int errors;
	public:
		CcodeSemantic();
		~CcodeSemantic();
		int my_init(void *p = nullptr);
		int check_file(char *path);
		int check_tokens(std::vector<CodeToken> &toks);
		int check_python(std::vector<CodeToken> &toks);
		int py_is_builtin(const std::string &name);
		int error_at(const CodeToken *t, const char *code, const char *message);
		int is_type_word(const char *text);
		size_t my_size() { return sizeof(CcodeSemantic); }
	};
}

using namespace n_code_semantic;

#endif
