#ifndef FINALLY_H
#define FINALLY_H

#include "keyword.h"

namespace n_finally {
	class Cfinally :public n_keyword::Ckeyword
	{
	public:
		Cfinally();
		int my_init(void *p=nullptr);
	};
}

using namespace n_finally;

#endif
