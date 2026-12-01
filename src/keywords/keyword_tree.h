#ifndef EEYWORDS_TREE_H
#define EEYWORDS_TREE_H

#include "code/code_parser.h"
#include "keyword_node.h"
#include "keyword.h"

#include <string>

namespace n_keyword {

	//Ckeyword_tree: scanner -> AST -> object code tree.
	//Reuses CcodeLexer/CcodeParser for tokens/AST, then wraps every CodeNode in a
	//Ckeyword_node and binds the keyword object that will execute this node.
	class Ckeyword_tree : public Object
	{
	public:
		Ckeyword_node *root;
		int nodes;
		int keywords;
		int errors;
		std::string language;//Round 073: carried from the knowledge file for the executor
	public:
		Ckeyword_tree();
		~Ckeyword_tree();
		int build(CodeNode &src);
		int build(CodeNode &src, const char *language);//Round 073: build and record language
		Ckeyword_node *build_node(CodeNode &src);
		std::string keyword_word(CodeNode &src);
		n_keyword::Ckeyword *make_keyword(const char *word);
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ckeyword_tree); }
	private:
		void bind(Ckeyword_node *node, CodeNode &src);
	};
}

using namespace n_keyword;

#endif
