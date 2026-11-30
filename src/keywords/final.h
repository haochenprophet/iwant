#ifndef FINAL_H
#define FINAL_H

#include "keyword.h"

namespace n_final {
	class Cfinal :public n_keyword::Ckeyword
	{
	public:
		Cfinal();
		int my_init(void *p=nullptr);
	};
}

using namespace n_final;

#endif
