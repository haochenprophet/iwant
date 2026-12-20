#ifndef _DECIMAL64_H
#define _DECIMAL64_H

#include "keyword.h"

namespace n__Decimal64 {
	class C_Decimal64 :public n_keyword::Ckeyword
	{
	public:
		C_Decimal64();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n__Decimal64;

#endif
