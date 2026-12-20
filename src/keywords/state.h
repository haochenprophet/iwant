#ifndef STATE_H
#define STATE_H

#include "keyword.h"

namespace n_state {
	class Cstate :public n_keyword::Ckeyword
	{
	public:
		Cstate();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_state;

#endif
