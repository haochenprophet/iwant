#ifndef _NULLABLE_H
#define _NULLABLE_H

#include "keyword.h"

namespace n__Nullable {
	class C_Nullable :public n_keyword::Ckeyword
	{
	public:
		C_Nullable();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n__Nullable;

#endif
