#ifndef K_REMOVE_H
#define K_REMOVE_H

#include "keyword.h"

namespace n_k_remove {
	class CKremove :public n_keyword::Ckeyword
	{
	public:
		CKremove();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_remove;

#endif
