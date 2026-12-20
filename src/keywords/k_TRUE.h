#ifndef K_TRUE_H_2
#define K_TRUE_H_2

#include "keyword.h"

namespace n_k_TRUE {
	class CKTRUE :public n_keyword::Ckeyword
	{
	public:
		CKTRUE();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_TRUE;

#endif
