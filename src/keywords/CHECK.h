#ifndef CHECK_H
#define CHECK_H

#include "keyword.h"

namespace n_CHECK {
	class CCHECK :public n_keyword::Ckeyword
	{
	public:
		CCHECK();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_CHECK;

#endif
