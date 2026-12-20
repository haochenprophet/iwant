#ifndef _ALIGNOF_H
#define _ALIGNOF_H

#include "keyword.h"

namespace n__Alignof {
	class C_Alignof :public n_keyword::Ckeyword
	{
	public:
		C_Alignof();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n__Alignof;

#endif
