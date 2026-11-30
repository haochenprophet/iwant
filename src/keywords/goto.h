#ifndef GOTO_H
#define GOTO_H

#include "keyword.h"

namespace n_goto {
	class Cgoto :public n_keyword::Ckeyword
	{
	public:
		Cgoto();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_goto;

#endif
