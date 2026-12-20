#ifndef K_FUNCTION_H
#define K_FUNCTION_H

#include "keyword.h"

namespace n_k_Function {
	class CKFunction :public n_keyword::Ckeyword
	{
	public:
		CKFunction();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_Function;

#endif
