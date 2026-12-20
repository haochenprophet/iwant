#ifndef DECIMAL_H
#define DECIMAL_H

#include "keyword.h"

namespace n_decimal {
	class Cdecimal :public n_keyword::Ckeyword
	{
	public:
		Cdecimal();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_decimal;

#endif
