#ifndef _ERROR_H
#define _ERROR_H

#include "keyword.h"

namespace n__error {
	class C_error :public n_keyword::Ckeyword
	{
	public:
		C_error();
		int my_init(void *p=nullptr);
	};
}

using namespace n__error;

#endif
