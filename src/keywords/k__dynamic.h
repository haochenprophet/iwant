#ifndef K__DYNAMIC_H
#define K__DYNAMIC_H

#include "keyword.h"

namespace n_k__dynamic {
	class CK_dynamic :public n_keyword::Ckeyword
	{
	public:
		CK_dynamic();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__dynamic;

#endif
