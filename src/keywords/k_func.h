#ifndef K_FUNC_H
#define K_FUNC_H

#include "keyword.h"

namespace n_k_func {
	class CKfunc :public n_keyword::Ckeyword
	{
	public:
		CKfunc();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_func;

#endif
