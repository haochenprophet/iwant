#ifndef SUSPEND_H
#define SUSPEND_H

#include "keyword.h"

namespace n_suspend {
	class Csuspend :public n_keyword::Ckeyword
	{
	public:
		Csuspend();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_suspend;

#endif
