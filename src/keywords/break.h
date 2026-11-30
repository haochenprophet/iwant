#ifndef BREAK_H
#define BREAK_H

#include "keyword.h"

namespace n_break {
	class Cbreak :public n_keyword::Ckeyword
	{
	public:
		Cbreak();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_break;

#endif
