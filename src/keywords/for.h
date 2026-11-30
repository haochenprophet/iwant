#ifndef FOR_H
#define FOR_H

#include "keyword.h"

namespace n_for {
	class Cfor :public n_keyword::Ckeyword
	{
	public:
		Cfor();
		int my_init(void *p=nullptr);
	};
}

using namespace n_for;

#endif
