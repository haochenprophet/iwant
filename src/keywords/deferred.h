#ifndef DEFERRED_H
#define DEFERRED_H

#include "keyword.h"

namespace n_deferred {
	class Cdeferred :public n_keyword::Ckeyword
	{
	public:
		Cdeferred();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_deferred;

#endif
