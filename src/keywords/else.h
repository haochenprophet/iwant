#ifndef ELSE_H
#define ELSE_H

#include "keyword.h"

namespace n_else {
	class Celse :public n_keyword::Ckeyword
	{
	public:
		Celse();
		int my_init(void *p=nullptr);
	};
}

using namespace n_else;

#endif
