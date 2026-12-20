#ifndef K_SUB_H
#define K_SUB_H

#include "keyword.h"

namespace n_k_sub {
	class CKsub :public n_keyword::Ckeyword
	{
	public:
		CKsub();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_sub;

#endif
