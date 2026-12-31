#ifndef K_FALSE_H_2
#define K_FALSE_H_2

#include "keyword.h"

namespace n_k_FALSE {
	class CKFALSE :public n_keyword::Ckeyword
	{
	public:
		CKFALSE();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_FALSE;

#endif
