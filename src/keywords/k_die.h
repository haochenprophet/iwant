#ifndef K_DIE_H
#define K_DIE_H

#include "keyword.h"

namespace n_k_die {
	class CKdie :public n_keyword::Ckeyword
	{
	public:
		CKdie();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_die;

#endif
