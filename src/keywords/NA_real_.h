#ifndef NA_REAL__H
#define NA_REAL__H

#include "keyword.h"

namespace n_NA_real_ {
	class CNA_real_ :public n_keyword::Ckeyword
	{
	public:
		CNA_real_();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_NA_real_;

#endif
