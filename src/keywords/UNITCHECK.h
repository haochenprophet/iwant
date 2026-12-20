#ifndef UNITCHECK_H
#define UNITCHECK_H

#include "keyword.h"

namespace n_UNITCHECK {
	class CUNITCHECK :public n_keyword::Ckeyword
	{
	public:
		CUNITCHECK();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_UNITCHECK;

#endif
