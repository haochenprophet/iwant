#ifndef ELIF_H
#define ELIF_H

#include "keyword.h"

namespace n_elif {
	class Celif :public n_keyword::Ckeyword
	{
	public:
		Celif();
		int my_init(void *p=nullptr);
	};
}

using namespace n_elif;

#endif
