#ifndef GOTO_H
#define GOTO_H

#include "keyword.h"

namespace n_goto {
	class Cgoto :public n_keyword::Ckeyword
	{
	public:
		Cgoto();
		int my_init(void *p=nullptr);
	};
}

using namespace n_goto;

#endif
