#ifndef K_SELF_H
#define K_SELF_H

#include "keyword.h"

namespace n_k_Self {
	class CKSelf :public n_keyword::Ckeyword
	{
	public:
		CKSelf();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_Self;

#endif
