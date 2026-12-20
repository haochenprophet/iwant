#ifndef K_TYPE_H
#define K_TYPE_H

#include "keyword.h"

namespace n_k_Type {
	class CKType :public n_keyword::Ckeyword
	{
	public:
		CKType();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_Type;

#endif
