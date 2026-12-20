#ifndef ASSIGN_H
#define ASSIGN_H

#include "keyword.h"

namespace n_assign {
	class Cassign :public n_keyword::Ckeyword
	{
	public:
		Cassign();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_assign;

#endif
