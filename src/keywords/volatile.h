#ifndef VOLATILE_H
#define VOLATILE_H

#include "keyword.h"

namespace n_volatile {
	class Cvolatile :public n_keyword::Ckeyword
	{
	public:
		Cvolatile();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_volatile;

#endif
