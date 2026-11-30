#ifndef ASSERT_H
#define ASSERT_H

#include "keyword.h"

namespace n_assert {
	class Cassert :public n_keyword::Ckeyword
	{
	public:
		Cassert();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_assert;

#endif
