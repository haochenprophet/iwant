#ifndef K_BOOL_H
#define K_BOOL_H

#include "keyword.h"

namespace n_k_BOOL {
	class CKBOOL :public n_keyword::Ckeyword
	{
	public:
		CKBOOL();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_BOOL;

#endif
