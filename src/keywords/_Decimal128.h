#ifndef _DECIMAL128_H
#define _DECIMAL128_H

#include "keyword.h"

namespace n__Decimal128 {
	class C_Decimal128 :public n_keyword::Ckeyword
	{
	public:
		C_Decimal128();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n__Decimal128;

#endif
