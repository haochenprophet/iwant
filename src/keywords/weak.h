#ifndef WEAK_H
#define WEAK_H

#include "keyword.h"

namespace n_weak {
	class Cweak :public n_keyword::Ckeyword
	{
	public:
		Cweak();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_weak;

#endif
