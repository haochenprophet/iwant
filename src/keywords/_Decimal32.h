#ifndef _DECIMAL32_H
#define _DECIMAL32_H

#include "keyword.h"

namespace n__Decimal32 {
	class C_Decimal32 :public n_keyword::Ckeyword
	{
	public:
		C_Decimal32();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n__Decimal32;

#endif
