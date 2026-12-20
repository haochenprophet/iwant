#ifndef K_PRINTF_H
#define K_PRINTF_H

#include "keyword.h"

namespace n_k_printf {
	class CKprintf :public n_keyword::Ckeyword
	{
	public:
		CKprintf();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_printf;

#endif
