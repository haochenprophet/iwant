#ifndef CATCH_H
#define CATCH_H

#include "keyword.h"

namespace n_catch {
	class Ccatch :public n_keyword::Ckeyword
	{
	public:
		Ccatch();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_catch;

#endif
