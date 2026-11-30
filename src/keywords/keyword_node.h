#ifndef EEYWORDS_NODE_H
#define EEYWORDS_NODE_H

#include "object/object.h"
#include "keyword_value.h"

#include <string>
#include <vector>

namespace n_keyword {
	class Ckeyword;
}

namespace n_keyword {

	//Ckeyword_node: object wrapper of one AST node. It owns children and the keyword object
	//bound to this node, and stores this node's independent result.
	class Ckeyword_node : public Object
	{
	public:
		std::string kind;
		std::string value;
		int line;
		int col;
		std::vector<Ckeyword_node*> kids;
		n_keyword::Cvalue result;
		n_keyword::Ckeyword *keyword;
	public:
		Ckeyword_node();
		~Ckeyword_node();
		Ckeyword_node *add(Ckeyword_node *kid);
		int child_count() const;
		Ckeyword_node *child(int index) const;
		size_t my_size() { return sizeof(Ckeyword_node); }
	};
}

using namespace n_keyword;

#endif
