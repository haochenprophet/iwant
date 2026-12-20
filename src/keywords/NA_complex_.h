#ifndef NA_COMPLEX__H
#define NA_COMPLEX__H

#include "keyword.h"

namespace n_NA_complex_ {
	class CNA_complex_ :public n_keyword::Ckeyword
	{
	public:
		CNA_complex_();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_NA_complex_;

#endif
