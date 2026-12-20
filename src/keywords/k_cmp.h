#ifndef K_CMP_H
#define K_CMP_H

#include "keyword.h"

namespace n_k_cmp {
	class CKcmp :public n_keyword::Ckeyword
	{
	public:
		CKcmp();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_cmp;

#endif
