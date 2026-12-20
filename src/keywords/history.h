#ifndef HISTORY_H
#define HISTORY_H

#include "keyword.h"

namespace n_history {
	class Chistory :public n_keyword::Ckeyword
	{
	public:
		Chistory();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_history;

#endif
