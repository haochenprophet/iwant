#ifndef K_FALSE_H
#define K_FALSE_H

#include "keyword.h"

namespace n_k_False {
	class CKFalse :public n_keyword::Ckeyword
	{
	public:
		CKFalse();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_False;

#endif
