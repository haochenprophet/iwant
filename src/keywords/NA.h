#ifndef NA_H
#define NA_H

#include "keyword.h"

namespace n_NA {
	class CNA :public n_keyword::Ckeyword
	{
	public:
		CNA();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_NA;

#endif
