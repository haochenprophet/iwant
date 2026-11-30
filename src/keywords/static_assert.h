#ifndef STATIC_ASSERT_H
#define STATIC_ASSERT_H

#include "keyword.h"

namespace n_static_assert {
	class Cstatic_assert :public n_keyword::Ckeyword
	{
	public:
		Cstatic_assert();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_static_assert;

#endif
