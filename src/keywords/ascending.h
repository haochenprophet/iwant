#ifndef ASCENDING_H
#define ASCENDING_H

#include "keyword.h"

namespace n_ascending {
	class Cascending :public n_keyword::Ckeyword
	{
	public:
		Cascending();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_ascending;

#endif
