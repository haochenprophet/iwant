#ifndef ACTOR_H
#define ACTOR_H

#include "keyword.h"

namespace n_actor {
	class Cactor :public n_keyword::Ckeyword
	{
	public:
		Cactor();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_actor;

#endif
