#ifndef ISSET_H
#define ISSET_H

#include "keyword.h"

namespace n_isset {
	class Cisset :public n_keyword::Ckeyword
	{
	public:
		Cisset();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_isset;

#endif
