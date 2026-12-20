#ifndef K__IS_H
#define K__IS_H

#include "keyword.h"

namespace n_k__is {
	class CK_is :public n_keyword::Ckeyword
	{
	public:
		CK_is();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__is;

#endif
