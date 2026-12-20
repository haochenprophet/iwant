#ifndef K_INIT_H
#define K_INIT_H

#include "keyword.h"

namespace n_k_INIT {
	class CKINIT :public n_keyword::Ckeyword
	{
	public:
		CKINIT();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_INIT;

#endif
