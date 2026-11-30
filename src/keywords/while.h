#ifndef WHILE_H
#define WHILE_H

#include "keyword.h"

namespace n_while {
	class Cwhile :public n_keyword::Ckeyword
	{
	public:
		Cwhile();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_while;

#endif
