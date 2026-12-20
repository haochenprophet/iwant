#ifndef K_COPY_H
#define K_COPY_H

#include "keyword.h"

namespace n_k_copy {
	class CKcopy :public n_keyword::Ckeyword
	{
	public:
		CKcopy();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_copy;

#endif
