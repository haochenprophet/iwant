#ifndef FOR_EACH_IN_H
#define FOR_EACH_IN_H

#include "keyword.h"

namespace n_for_each_in {
	class Cfor_each_in :public n_keyword::Ckeyword
	{
	public:
		Cfor_each_in();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_for_each_in;

#endif
