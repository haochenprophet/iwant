#ifndef INIT_H
#define INIT_H

#include "keyword.h"

namespace n_init {
	class Cinit :public n_keyword::Ckeyword
	{
	public:
		Cinit();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_init;

#endif
