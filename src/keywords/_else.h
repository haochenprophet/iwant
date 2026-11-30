#ifndef _ELSE_H
#define _ELSE_H

#include "keyword.h"

namespace n__else {
	class C_else :public n_keyword::Ckeyword
	{
	public:
		C_else();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n__else;

#endif
