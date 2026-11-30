#ifndef CODE_TREE_H
#define CODE_TREE_H

#include "code_lexer.h"
#include <map>
#include <string>
#include <vector>

namespace n_code_tree {

	//One element of the unified code tree (language independent).
	struct CodeTreeItem
	{
		std::string kind;   //Module/Class/Struct/Interface/Enum/Namespace/Function/Constructor/Destructor/Variable/Parameter/Control/Comment/Import/Block/Decorator
		std::string name;
		std::string type;   //declared type / keyword that created the item
		std::string value;  //signature / initializer summary
		int line;
		int col;
		int depth;
		int parent;
		std::vector<int> kids;
	};

	//Language profile: keywords that drive tree building.
	struct CodeLangProfile
	{
		std::string lang;
		int indent_family;//1=python-like indentation, 0=brace languages
		int name_first;//1=declaration is "name type" (Go style)
		std::vector<std::string> class_words;
		std::vector<std::string> type_words;
		std::vector<std::string> control_words;
		std::vector<std::string> modifier_words;
	};

	//Ccode_tree: build a traversable code tree (classes/functions/variables/parameters...) for
	//C++/Java/Python/PHP and other brace/indent languages, from the shared lexer token stream.
	class Ccode_tree : public Object
	{
	public:
		CcodeKnowledge knowledge;
		CcodeLexer lexer;
		std::vector<CodeTreeItem> items;
		std::string language;
		std::map<std::string, CodeLangProfile> profiles;
	public:
		Ccode_tree();
		~Ccode_tree();
		int my_init(void *p = nullptr);
		int build_file(char *path, char *lang);
		int build_tokens(std::vector<CodeToken> &toks, const std::string &lang);
		int make_profile(const std::string &lang, CodeLangProfile &p);
		int load_profiles(const char *path);
		std::string detect_lang(const std::string &path, const std::string &lang);
		int add_item(int parent, const char *kind, const std::string &name, const std::string &type,
			const std::string &value, int line, int col);
		int find(const char *kind, const char *name, std::vector<int> &out);
		int find_all(const char *kind, std::vector<int> &out);
		int find_contains(const char *kind, const char *name, std::vector<int> &out);
		std::string path_of(int index);
		void traverse(std::vector<int> &order);
		int dump();
		int stats();
		int help();
		std::string to_json();
		std::string to_json_hits(std::vector<int> &hits);
		int export_json(char *path);
		size_t my_size() { return sizeof(Ccode_tree); }
	private:
		void build_braces(std::vector<CodeToken> &toks, CodeLangProfile &p);
		void build_indent(std::vector<CodeToken> &toks, CodeLangProfile &p);
		bool is_js_arrow(std::vector<CodeToken> &toks, size_t i, CodeLangProfile &p, size_t &name_index,
			size_t &params_open, size_t &single_param, size_t &arrow_index);
		void bind_decorators(int target, std::vector<int> &decorators);
		void move_item(int index, int parent);
		int parse_params(int fn, std::vector<CodeToken> &toks, size_t open_paren, CodeLangProfile &p);
		int parse_py_params(int fn, std::vector<CodeToken> &toks, size_t open_paren);
		bool is_word(const CodeToken &t, const char *word);
		bool in_list(const std::string &s, const std::vector<std::string> &list);
		bool is_type(const CodeToken &t, CodeLangProfile &p);
	};
}

using namespace n_code_tree;

#endif
