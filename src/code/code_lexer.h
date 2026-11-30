#ifndef CODE_LEXER_H
#define CODE_LEXER_H

#include "code_knowledge.h"
#include <string>
#include <vector>

namespace n_code_lexer {

	enum CodeTokenKind
	{
		code_identifier = 0,
		code_number = 1,
		code_string = 2,
		code_keyword = 3,
		code_operator = 4,
		code_punct = 5,
		code_comment = 6,
		code_error = 7,
		code_indent = 8,
		code_dedent = 9,
		code_newline = 10,
	};

	struct CodeToken
	{
		int kind;
		std::string text;
		int line;
		int col;
	};

	class CcodeLexer : public Object
	{
	public:
		CcodeKnowledge knowledge;
	public:
		CcodeLexer();
		~CcodeLexer();
		int my_init(void *p = nullptr);
		int scan(char *path, std::vector<CodeToken> &out);
		int scan_c_like(char *path, std::vector<CodeToken> &out);
		int scan_python(char *path, std::vector<CodeToken> &out);
		int dump(std::vector<CodeToken> &tokens);
		static const char *kind_name(int kind);
		size_t my_size() { return sizeof(CcodeLexer); }
	};
}

using namespace n_code_lexer;

#endif
