#ifndef NO_H
#define NO_H

#include "keyword.h"

namespace n_NO {
	class CNO :public n_keyword::Ckeyword
	{
	public:
		CNO();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_NO;

#endif
