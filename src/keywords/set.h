#ifndef SET_H
#define SET_H

#include "keyword.h"

namespace n_set {
	class Cset :public n_keyword::Ckeyword
	{
	public:
		Cset();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_set;

#endif
