#ifndef SELECT_H
#define SELECT_H

#include "keyword.h"

namespace n_select {
	class Cselect :public n_keyword::Ckeyword
	{
	public:
		Cselect();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_select;

#endif
