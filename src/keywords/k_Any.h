#ifndef K_ANY_H
#define K_ANY_H

#include "keyword.h"

namespace n_k_Any {
	class CKAny :public n_keyword::Ckeyword
	{
	public:
		CKAny();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_Any;

#endif
