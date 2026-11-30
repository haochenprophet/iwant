#ifndef USE_H
#define USE_H

#include "keyword.h"

namespace n_use {
	class Cuse :public n_keyword::Ckeyword
	{
	public:
		Cuse();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_use;

#endif
