#ifndef ANY_H
#define ANY_H

#include "keyword.h"

namespace n_any {
	class Cany :public n_keyword::Ckeyword
	{
	public:
		Cany();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_any;

#endif
