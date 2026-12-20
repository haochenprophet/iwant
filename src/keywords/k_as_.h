#ifndef K_AS__H
#define K_AS__H

#include "keyword.h"

namespace n_k_as_ {
	class CKas_ :public n_keyword::Ckeyword
	{
	public:
		CKas_();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_as_;

#endif
