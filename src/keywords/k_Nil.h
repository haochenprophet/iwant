#ifndef K_NIL_H
#define K_NIL_H

#include "keyword.h"

namespace n_k_Nil {
	class CKNil :public n_keyword::Ckeyword
	{
	public:
		CKNil();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_Nil;

#endif
