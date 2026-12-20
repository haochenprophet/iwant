#ifndef _NORETURN_H
#define _NORETURN_H

#include "keyword.h"

namespace n__Noreturn {
	class C_Noreturn :public n_keyword::Ckeyword
	{
	public:
		C_Noreturn();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n__Noreturn;

#endif
