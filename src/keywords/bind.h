#ifndef BIND_H
#define BIND_H

#include "keyword.h"

namespace n_bind {
	class Cbind :public n_keyword::Ckeyword
	{
	public:
		Cbind();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_bind;

#endif
