#ifndef K_TRUE_H
#define K_TRUE_H

#include "keyword.h"

namespace n_k_True {
	class CKTrue :public n_keyword::Ckeyword
	{
	public:
		CKTrue();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_True;

#endif
