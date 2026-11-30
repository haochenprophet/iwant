#ifndef REQUIRE_H
#define REQUIRE_H

#include "keyword.h"

namespace n_require {
	class Crequire :public n_keyword::Ckeyword
	{
	public:
		Crequire();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_require;

#endif
