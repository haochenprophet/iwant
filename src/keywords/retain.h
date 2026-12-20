#ifndef RETAIN_H
#define RETAIN_H

#include "keyword.h"

namespace n_retain {
	class Cretain :public n_keyword::Ckeyword
	{
	public:
		Cretain();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_retain;

#endif
