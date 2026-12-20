#ifndef K_SYMBOL_H
#define K_SYMBOL_H

#include "keyword.h"

namespace n_k_symbol {
	class CKsymbol :public n_keyword::Ckeyword
	{
	public:
		CKsymbol();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_symbol;

#endif
