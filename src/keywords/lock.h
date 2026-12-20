#ifndef LOCK_H
#define LOCK_H

#include "keyword.h"

namespace n_lock {
	class Clock :public n_keyword::Ckeyword
	{
	public:
		Clock();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_lock;

#endif
