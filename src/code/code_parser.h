#ifndef CODE_PARSER_H
#define CODE_PARSER_H

#include "code_lexer.h"
#include <map>
#include <set>
#include <string>
#include <vector>

namespace n_code_parser {

	struct CodeNode
	{
		std::string kind;
		std::string value;
		std::vector<CodeNode> kids;
		int line = 0;
		int col = 0;
	};

	//C-like subset parser: declarations / assignment / if / while / return / block / expressions
	class CcodeParser : public Object
	{
	public:
		CcodeKnowledge knowledge;
		CcodeLexer lexer;
		std::vector<CodeToken> tokens;
		CodeNode root;
		size_t pos;
		int errors;
		std::string cur_class;//P83: enclosing class name, for constructor/destructor member detection
		std::set<std::string> seen_classes;//P97: class names recorded by parse_class, for custom type declarations
	public:
		CcodeParser();
		~CcodeParser();
		int my_init(void *p = nullptr);
		int parse_file(char *path);
		int parse_tokens(std::vector<CodeToken> &toks);
		int parse_python();
		int dump();
		int count_nodes(CodeNode &n);
		int count_positioned(CodeNode &n);
		void node_stats(CodeNode &n, std::map<std::string, int> &counts);
		size_t my_size() { return sizeof(CcodeParser); }
	private:
		const CodeToken *peek();
		const CodeToken *peek_n(size_t n);
		int is_ctor_or_dtor();
		int accept_punct(const char *text);
		int accept_word(const char *text);
		int is_type_word(const char *text);
		int is_custom_type_name(const std::string &text);
		int parse_decl_type(std::string &type);
		int is_decl_start();
		int parse_param(CodeNode &p);
		int expect_punct(const char *text, const char *what);
		void error(const char *msg);
		void mark(CodeNode &n);
		void skip_comments();
		CodeNode parse_declaration();
		CodeNode parse_statement();
		CodeNode parse_class();
		CodeNode parse_enum();
		CodeNode parse_typedef();
		CodeNode parse_ctor_dtor();
		CodeNode parse_block();
		CodeNode parse_expression(int min_prec);
		CodeNode parse_primary();
		CodeNode parse_postfix(CodeNode base);
		int parse_function(CodeNode &n, int is_ctor);
		int precedence_of(const std::string &op);
		int is_right_assoc(const std::string &op);
		void dump_node(CodeNode &n, int depth);
		//python indentation grammar helpers
		void skip_python_noise();
		void skip_python_comments();
		int accept_python_word(const char *text);
		int expect_python_newline();
		int expect_python_indent();
		int expect_python_dedent();
		CodeNode parse_python_statement();
		CodeNode parse_python_suite();
		CodeNode parse_python_def();
		CodeNode parse_python_if();
		CodeNode parse_python_if_tail();
		CodeNode parse_python_while();
		CodeNode parse_python_for();
		CodeNode parse_python_return();
		CodeNode parse_python_try();
		CodeNode parse_python_raise();
		CodeNode parse_python_assert();
		CodeNode parse_python_with();
		CodeNode parse_python_class();
		CodeNode parse_python_simple();
	};
}

using namespace n_code_parser;

#endif
