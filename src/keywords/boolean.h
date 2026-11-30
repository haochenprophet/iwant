#ifndef BOOLEAN_H
#define BOOLEAN_H

#include "keyword.h"

namespace n_boolean {
	class Cboolean :public n_keyword::Ckeyword
	{
	public:
		Cboolean();
		int my_init(void *p=nullptr);
	};
}

using namespace n_boolean;

#endif
