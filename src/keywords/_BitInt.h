#ifndef _BITINT_H
#define _BITINT_H

#include "keyword.h"

namespace n__BitInt {
	class C_BitInt :public n_keyword::Ckeyword
	{
	public:
		C_BitInt();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n__BitInt;

#endif
