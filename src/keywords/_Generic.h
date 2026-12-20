#ifndef _GENERIC_H
#define _GENERIC_H

#include "keyword.h"

namespace n__Generic {
	class C_Generic :public n_keyword::Ckeyword
	{
	public:
		C_Generic();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n__Generic;

#endif
