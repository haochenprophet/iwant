#ifndef K_DEFINED__H
#define K_DEFINED__H

#include "keyword.h"

namespace n_k_defined_ {
	class CKdefined_ :public n_keyword::Ckeyword
	{
	public:
		CKdefined_();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_defined_;

#endif
