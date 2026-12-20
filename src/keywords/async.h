#ifndef ASYNC_H
#define ASYNC_H

#include "keyword.h"

namespace n_async {
	class Casync :public n_keyword::Ckeyword
	{
	public:
		Casync();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_async;

#endif
