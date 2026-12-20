#ifndef DEFER_H
#define DEFER_H

#include "keyword.h"

namespace n_defer {
	class Cdefer :public n_keyword::Ckeyword
	{
	public:
		Cdefer();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_defer;

#endif
