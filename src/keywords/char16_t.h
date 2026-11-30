#ifndef CHAR16_T_H
#define CHAR16_T_H

#include "keyword.h"

namespace n_char16_t {
	class Cchar16_t :public n_keyword::Ckeyword
	{
	public:
		Cchar16_t();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_char16_t;

#endif
