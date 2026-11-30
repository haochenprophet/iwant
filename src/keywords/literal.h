#ifndef LITERAL_H
#define LITERAL_H

#include "keyword.h"

namespace n_literal {
	class Cliteral :public n_keyword::Ckeyword
	{
	public:
		Cliteral();
		int my_init(void *p=nullptr);
	};
}

using namespace n_literal;

#endif
