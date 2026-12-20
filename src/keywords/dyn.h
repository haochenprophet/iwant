#ifndef DYN_H
#define DYN_H

#include "keyword.h"

namespace n_dyn {
	class Cdyn :public n_keyword::Ckeyword
	{
	public:
		Cdyn();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_dyn;

#endif
