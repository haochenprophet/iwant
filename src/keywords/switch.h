#ifndef SWITCH_H
#define SWITCH_H

#include "keyword.h"

namespace n_switch {
	class Cswitch :public n_keyword::Ckeyword
	{
	public:
		Cswitch();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_switch;

#endif
