#ifndef SUPER_H
#define SUPER_H

#include "keyword.h"

namespace n_super {
	class Csuper :public n_keyword::Ckeyword
	{
	public:
		Csuper();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_super;

#endif
