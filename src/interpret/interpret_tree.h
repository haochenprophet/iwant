#ifndef INTERPRET_TREE_H
#define INTERPRET_TREE_H

#include "code/code_parser.h"
#include "interpret/interpret_node.h"
#include "keywords/keyword.h"

#include <string>

namespace n_interpret {

	//Ctree: scanner -> AST -> object code tree.
	//Reuses CcodeLexer/CcodeParser for tokens/AST, then wraps every CodeNode in a
	//Cnode and binds the keyword object that will execute this node.
	class Ctree : public Object
	{
	public:
		Cnode *root;
		int nodes;
		int keywords;
		int errors;
	public:
		Ctree();
		~Ctree();
		int build(CodeNode &src);
		Cnode *build_node(CodeNode &src);
		std::string keyword_word(CodeNode &src);
		n_keyword::Ckeyword *make_keyword(const char *word);
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ctree); }
	private:
		void bind(Cnode *node, CodeNode &src);
	};
}

using namespace n_interpret;

#endif
