#ifndef LIST_H
#define LIST_H

#include "keyword.h"

namespace n_list {
	class Clist :public n_keyword::Ckeyword
	{
	public:
		Clist();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_list;

#endif
