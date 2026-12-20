#ifndef K_UNDERSCORE_H
#define K_UNDERSCORE_H

#include "keyword.h"

namespace n_k_underscore {
	class CKunderscore :public n_keyword::Ckeyword
	{
	public:
		CKunderscore();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_underscore;

#endif
