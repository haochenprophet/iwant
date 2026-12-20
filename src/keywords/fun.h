#ifndef FUN_H
#define FUN_H

#include "keyword.h"

namespace n_fun {
	class Cfun :public n_keyword::Ckeyword
	{
	public:
		Cfun();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_fun;

#endif
