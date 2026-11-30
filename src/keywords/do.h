#ifndef DO_H
#define DO_H

#include "keyword.h"

namespace n_do {
	class Cdo :public n_keyword::Ckeyword
	{
	public:
		Cdo();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_do;

#endif
