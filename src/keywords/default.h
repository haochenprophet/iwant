#ifndef DEFAULT_H
#define DEFAULT_H

#include "keyword.h"

namespace n_default {
	class Cdefault :public n_keyword::Ckeyword
	{
	public:
		Cdefault();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_default;

#endif
