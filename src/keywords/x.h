#ifndef X_H
#define X_H

#include "keyword.h"

namespace n_x {
	class Cx :public n_keyword::Ckeyword
	{
	public:
		Cx();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_x;

#endif
