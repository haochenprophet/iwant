#ifndef CONTINUE_H
#define CONTINUE_H

#include "keyword.h"

namespace n_continue {
	class Ccontinue :public n_keyword::Ckeyword
	{
	public:
		Ccontinue();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_continue;

#endif
