#ifndef NA_INTEGER__H
#define NA_INTEGER__H

#include "keyword.h"

namespace n_NA_integer_ {
	class CNA_integer_ :public n_keyword::Ckeyword
	{
	public:
		CNA_integer_();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_NA_integer_;

#endif
