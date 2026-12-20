#ifndef KEYWORDS_IN_H
#define KEYWORDS_IN_H

#include "keyword.h"

namespace n_in {
	class Cin :public n_keyword::Ckeyword
	{
	public:
		Cin();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_in;

#endif
