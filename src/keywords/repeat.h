#ifndef REPEAT_H
#define REPEAT_H

#include "keyword.h"

namespace n_repeat {
	class Crepeat :public n_keyword::Ckeyword
	{
	public:
		Crepeat();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_repeat;

#endif
