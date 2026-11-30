#include "interpret_node.h"
#include "keywords/keyword.h"

namespace n_interpret {

	Cnode::Cnode()
	{
		this->line = 0;
		this->col = 0;
		this->keyword = nullptr;
	}

	Cnode::~Cnode()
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

	Cnode *Cnode::add(Cnode *kid)
	{
		if (kid) this->kids.push_back(kid);
		return kid;
	}

	int Cnode::child_count() const
	{
		return (int)this->kids.size();
	}

	Cnode *Cnode::child(int index) const
	{
		if (index < 0 || index >= (int)this->kids.size()) return nullptr;
		return this->kids[(size_t)index];
	}
}

//#define INTERPRET_NODE_TEST 0//1
#if INTERPRET_NODE_TEST
int main()
{
	Cnode root;
	root.add(new Cnode());
	return root.child_count() == 1 ? 0 : 1;
}
#endif
