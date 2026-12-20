#ifndef NAN_H
#define NAN_H

#include "keyword.h"

namespace n_NaN {
	class CNaN :public n_keyword::Ckeyword
	{
	public:
		CNaN();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_NaN;

#endif
