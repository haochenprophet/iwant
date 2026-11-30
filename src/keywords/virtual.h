#ifndef VIRTUAL_H
#define VIRTUAL_H

#include "keyword.h"

namespace n_virtual {
	class Cvirtual :public n_keyword::Ckeyword
	{
	public:
		Cvirtual();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_virtual;

#endif
