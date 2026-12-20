#ifndef K__PROTECTED_H
#define K__PROTECTED_H

#include "keyword.h"

namespace n_k__protected {
	class CK_protected :public n_keyword::Ckeyword
	{
	public:
		CK_protected();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__protected;

#endif
