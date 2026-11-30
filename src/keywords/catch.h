#ifndef CATCH_H
#define CATCH_H

#include "keyword.h"

namespace n_catch {
	class Ccatch :public n_keyword::Ckeyword
	{
	public:
		Ccatch();
		int my_init(void *p=nullptr);
	};
}

using namespace n_catch;

#endif
