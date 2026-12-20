#ifndef UNDEFINED_H
#define UNDEFINED_H

#include "keyword.h"

namespace n_undefined {
	class Cundefined :public n_keyword::Ckeyword
	{
	public:
		Cundefined();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_undefined;

#endif
