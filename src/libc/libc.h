#ifndef LIBC_H
#define LIBC_H

#include "object/object.h"
#include "libc_registry.h"
#include "libc_function.h"

namespace n_libc {
	class Clibc :public Object
	{
	public:
		Clibc();
		~Clibc();
		int my_init(void *p=nullptr) override;
		size_t my_size() override { return sizeof(Clibc); }
		ClibcRegistry &get_registry() { return this->registry; }
		ClibcFunctionHub &functions() { return this->functions_; }
		int deal_cmd(int argc, char *argv[]) override;
		bool can_call_expression(const std::string &alias,
			const std::vector<Cexpr_value> &args) const override;
		int invoke_call_expression(const std::string &alias,
			const std::vector<Cexpr_value> &args, Cexpr_result &result) override;

	private:
		ClibcRegistry registry;
		ClibcFunctionHub functions_;
	};
}

using namespace n_libc;

#endif
