#ifndef LET_H
#define LET_H

#include "keyword.h"

namespace n_let {
	class Clet :public n_keyword::Ckeyword
	{
	public:
		Clet();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_let;

#endif
