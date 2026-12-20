#ifndef MIXIN_H
#define MIXIN_H

#include "keyword.h"

namespace n_mixin {
	class Cmixin :public n_keyword::Ckeyword
	{
	public:
		Cmixin();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_mixin;

#endif
