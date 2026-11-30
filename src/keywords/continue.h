#ifndef CONTINUE_H
#define CONTINUE_H

#include "keyword.h"

namespace n_continue {
	class Ccontinue :public n_keyword::Ckeyword
	{
	public:
		Ccontinue();
		int my_init(void *p=nullptr);
	};
}

using namespace n_continue;

#endif
