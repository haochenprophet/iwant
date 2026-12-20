#ifndef BOX_H
#define BOX_H

#include "keyword.h"

namespace n_box {
	class Cbox :public n_keyword::Ckeyword
	{
	public:
		Cbox();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_box;

#endif
