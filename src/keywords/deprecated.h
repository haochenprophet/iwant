#ifndef DEPRECATED_H
#define DEPRECATED_H

#include "keyword.h"

namespace n_deprecated {
	class Cdeprecated :public n_keyword::Ckeyword
	{
	public:
		Cdeprecated();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_deprecated;

#endif
