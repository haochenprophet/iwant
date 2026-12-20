#ifndef KILL_H
#define KILL_H

#include "keyword.h"

namespace n_kill {
	class Ckill :public n_keyword::Ckeyword
	{
	public:
		Ckill();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_kill;

#endif
