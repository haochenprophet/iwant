#ifndef ELSIF_H
#define ELSIF_H

#include "keyword.h"

namespace n_elsif {
	class Celsif :public n_keyword::Ckeyword
	{
	public:
		Celsif();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_elsif;

#endif
