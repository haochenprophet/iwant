#ifndef K_CONTEXT_H
#define K_CONTEXT_H

#include "keyword.h"

namespace n_k_context {
	class CKcontext :public n_keyword::Ckeyword
	{
	public:
		CKcontext();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_context;

#endif
