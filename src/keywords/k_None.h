#ifndef K_NONE_H
#define K_NONE_H

#include "keyword.h"

namespace n_k_None {
	class CKNone :public n_keyword::Ckeyword
	{
	public:
		CKNone();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_None;

#endif
