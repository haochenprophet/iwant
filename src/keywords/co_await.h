#ifndef CO_AWAIT_H
#define CO_AWAIT_H

#include "keyword.h"

namespace n_co_await {
	class Cco_await :public n_keyword::Ckeyword
	{
	public:
		Cco_await();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_co_await;

#endif
