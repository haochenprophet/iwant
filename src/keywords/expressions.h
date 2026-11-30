#ifndef EXPRESSIONS_H
#define EXPRESSIONS_H

#include "keyword.h"

namespace n_expressions {
	class Cexpressions :public n_keyword::Ckeyword
	{
	public:
		Cexpressions();
		int my_init(void *p=nullptr);
	};
}

using namespace n_expressions;

#endif
