#ifndef K_END_H
#define K_END_H

#include "keyword.h"

namespace n_k_END {
	class CKEND :public n_keyword::Ckeyword
	{
	public:
		CKEND();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_END;

#endif
