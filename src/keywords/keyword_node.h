#ifndef INTERPRET_NODE_H
#define INTERPRET_NODE_H

#include "object/object.h"
#include "runtime/value.h"

#include <string>
#include <vector>

namespace n_keyword {
	class Ckeyword;
}

namespace n_interpret {

	//Cnode: object wrapper of one AST node. It owns children and the keyword object
	//bound to this node, and stores this node's independent result.
	class Cnode : public Object
	{
	public:
		std::string kind;
		std::string value;
		int line;
		int col;
		std::vector<Cnode*> kids;
		n_runtime::Cvalue result;
		n_keyword::Ckeyword *keyword;
	public:
		Cnode();
		~Cnode();
		Cnode *add(Cnode *kid);
		int child_count() const;
		Cnode *child(int index) const;
		size_t my_size() { return sizeof(Cnode); }
	};
}

using namespace n_interpret;

#endif
