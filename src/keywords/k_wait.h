#ifndef K_WAIT_H
#define K_WAIT_H

#include "keyword.h"

namespace n_k_wait {
	class CKwait :public n_keyword::Ckeyword
	{
	public:
		CKwait();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_wait;

#endif
