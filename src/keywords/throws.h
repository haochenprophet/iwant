#ifndef THROWS_H
#define THROWS_H

#include "keyword.h"

namespace n_throws {
	class Cthrows :public n_keyword::Ckeyword
	{
	public:
		Cthrows();
		int my_init(void *p=nullptr);
	};
}

using namespace n_throws;

#endif
