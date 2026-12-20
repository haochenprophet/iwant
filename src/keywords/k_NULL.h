#ifndef K_NULL_H
#define K_NULL_H

#include "keyword.h"

namespace n_k_NULL {
	class CKNULL :public n_keyword::Ckeyword
	{
	public:
		CKNULL();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_NULL;

#endif
