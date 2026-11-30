#ifndef CODE_VERIFY_H
#define CODE_VERIFY_H

#include "code_gen.h"
#include "code_semantic.h"
#include <string>

namespace n_code_verify {

	//CcodeVerify: generate -> semantic gate -> external compiler/interpreter -> structured result.
	class CcodeVerify : public Object
	{
	public:
		CcodeKnowledge knowledge;
		CcodeGen gen;
		CcodeSemantic sem;
		std::string artifact;
		std::string log_text;
		int last_exit;
	public:
		CcodeVerify();
		~CcodeVerify();
		int my_init(void *p = nullptr);
		int verify_file(char *source, char *target);
		int temp_path(std::string &base, const char *suffix);
		int read_log(char *path, std::string &text, size_t max_size);
		size_t my_size() { return sizeof(CcodeVerify); }
	};
}

using namespace n_code_verify;

#endif
