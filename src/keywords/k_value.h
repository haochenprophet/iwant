#ifndef K_VALUE_H
#define K_VALUE_H

#include "keyword.h"

namespace n_k_value {
	class CKvalue :public n_keyword::Ckeyword
	{
	public:
		CKvalue();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_value;

#endif
