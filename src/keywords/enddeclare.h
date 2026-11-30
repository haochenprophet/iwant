#ifndef ENDDECLARE_H
#define ENDDECLARE_H

#include "keyword.h"

namespace n_enddeclare {
	class Cenddeclare :public n_keyword::Ckeyword
	{
	public:
		Cenddeclare();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_enddeclare;

#endif
