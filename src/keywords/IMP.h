#ifndef IMP_H
#define IMP_H

#include "keyword.h"

namespace n_IMP {
	class CIMP :public n_keyword::Ckeyword
	{
	public:
		CIMP();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_IMP;

#endif
