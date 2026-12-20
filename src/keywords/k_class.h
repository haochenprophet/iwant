#ifndef K_CLASS_H
#define K_CLASS_H

#include "keyword.h"

namespace n_k_class {
	class CKclass :public n_keyword::Ckeyword
	{
	public:
		CKclass();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_class;

#endif
