#ifndef THEN_H
#define THEN_H

#include "keyword.h"

namespace n_then {
	class Cthen :public n_keyword::Ckeyword
	{
	public:
		Cthen();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_then;

#endif
