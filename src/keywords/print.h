#ifndef PRINT_H
#define PRINT_H

#include "keyword.h"

namespace n_print {
	class Cprint :public n_keyword::Ckeyword
	{
	public:
		Cprint();
		int my_init(void *p=nullptr);
	};
}

using namespace n_print;

#endif
