#ifndef _STATIC_ASSERT_H
#define _STATIC_ASSERT_H

#include "keyword.h"

namespace n__Static_assert {
	class C_Static_assert :public n_keyword::Ckeyword
	{
	public:
		C_Static_assert();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n__Static_assert;

#endif
