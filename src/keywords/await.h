#ifndef AWAIT_H
#define AWAIT_H

#include "keyword.h"

namespace n_await {
	class Cawait :public n_keyword::Ckeyword
	{
	public:
		Cawait();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_await;

#endif
