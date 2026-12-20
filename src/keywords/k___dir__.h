#ifndef K___DIR___H
#define K___DIR___H

#include "keyword.h"

namespace n_k___dir__ {
	class CK__dir__ :public n_keyword::Ckeyword
	{
	public:
		CK__dir__();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k___dir__;

#endif
