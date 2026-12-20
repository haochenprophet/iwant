#ifndef BECOME_H
#define BECOME_H

#include "keyword.h"

namespace n_become {
	class Cbecome :public n_keyword::Ckeyword
	{
	public:
		Cbecome();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_become;

#endif
