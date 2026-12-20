#ifndef CONVENIENCE_H
#define CONVENIENCE_H

#include "keyword.h"

namespace n_convenience {
	class Cconvenience :public n_keyword::Ckeyword
	{
	public:
		Cconvenience();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_convenience;

#endif
