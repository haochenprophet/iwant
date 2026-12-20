#ifndef _NONNULL_H
#define _NONNULL_H

#include "keyword.h"

namespace n__Nonnull {
	class C_Nonnull :public n_keyword::Ckeyword
	{
	public:
		C_Nonnull();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n__Nonnull;

#endif
