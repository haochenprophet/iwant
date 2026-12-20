#ifndef DIDSET_H
#define DIDSET_H

#include "keyword.h"

namespace n_didSet {
	class CdidSet :public n_keyword::Ckeyword
	{
	public:
		CdidSet();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_didSet;

#endif
