#ifndef __DELEGATE_H
#define __DELEGATE_H

#include "keyword.h"

namespace n___delegate {
	class C__delegate :public n_keyword::Ckeyword
	{
	public:
		C__delegate();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___delegate;

#endif
