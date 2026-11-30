#ifndef RETURN_H
#define RETURN_H

#include "keyword.h"

namespace n_return {
	class Creturn :public n_keyword::Ckeyword
	{
	public:
		Creturn();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_return;

#endif
