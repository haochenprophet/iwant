#ifndef Y_H
#define Y_H

#include "keyword.h"

namespace n_y {
	class Cy :public n_keyword::Ckeyword
	{
	public:
		Cy();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_y;

#endif
