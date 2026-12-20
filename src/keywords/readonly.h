#ifndef READONLY_H
#define READONLY_H

#include "keyword.h"

namespace n_readonly {
	class Creadonly :public n_keyword::Ckeyword
	{
	public:
		Creadonly();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_readonly;

#endif
