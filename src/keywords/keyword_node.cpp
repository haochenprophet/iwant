#include "keyword_node.h"
#include "keyword.h"

namespace n_keyword {

	Ckeyword_node::Ckeyword_node()
	{
		this->line = 0;
		this->col = 0;
		this->keyword = nullptr;
	}

	Ckeyword_node::~Ckeyword_node()
	{
		size_t i;

		for (i = 0; i < this->kids.size(); ++i) delete this->kids[i];
		this->kids.clear();
		if (this->keyword)
		{
			delete this->keyword;
			this->keyword = nullptr;
		}
	}

	Ckeyword_node *Ckeyword_node::add(Ckeyword_node *kid)
	{
		if (kid) this->kids.push_back(kid);
		return kid;
	}

	int Ckeyword_node::child_count() const
	{
		return (int)this->kids.size();
	}

	Ckeyword_node *Ckeyword_node::child(int index) const
	{
		if (index < 0 || index >= (int)this->kids.size()) return nullptr;
		return this->kids[(size_t)index];
	}
}

//#define KEYWORD_NODE_TEST 0//1
#if KEYWORD_NODE_TEST
int main()
{
	Ckeyword_node root;
	root.add(new Ckeyword_node());
	return root.child_count() == 1 ? 0 : 1;
}
#endif
