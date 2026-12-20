#ifndef K_TEST_H
#define K_TEST_H

#include "keyword.h"

namespace n_k_test {
	class CKtest :public n_keyword::Ckeyword
	{
	public:
		CKtest();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_test;

#endif
