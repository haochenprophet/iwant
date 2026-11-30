#ifndef FOREACH_H
#define FOREACH_H

#include "keyword.h"

namespace n_foreach {
	class Cforeach :public n_keyword::Ckeyword
	{
	public:
		Cforeach();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_foreach;

#endif
