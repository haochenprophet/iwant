#ifndef K_NEVER_H
#define K_NEVER_H

#include "keyword.h"

namespace n_k_Never {
	class CKNever :public n_keyword::Ckeyword
	{
	public:
		CKNever();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_Never;

#endif
