#ifndef K__IN_H
#define K__IN_H

#include "keyword.h"

namespace n_k__in {
	class CK_in :public n_keyword::Ckeyword
	{
	public:
		CK_in();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__in;

#endif
