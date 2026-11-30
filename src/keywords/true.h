#ifndef TRUE_H
#define TRUE_H

#include "keyword.h"

namespace n_true {
	class Ctrue :public n_keyword::Ckeyword
	{
	public:
		Ctrue();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_true;

#endif
