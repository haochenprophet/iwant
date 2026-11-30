#ifndef ENDDECLARE_H
#define ENDDECLARE_H

#include "keyword.h"

namespace n_enddeclare {
	class Cenddeclare :public n_keyword::Ckeyword
	{
	public:
		Cenddeclare();
		int my_init(void *p=nullptr);
	};
}

using namespace n_enddeclare;

#endif
