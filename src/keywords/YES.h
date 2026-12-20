#ifndef YES_H
#define YES_H

#include "keyword.h"

namespace n_YES {
	class CYES :public n_keyword::Ckeyword
	{
	public:
		CYES();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_YES;

#endif
