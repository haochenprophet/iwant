#ifndef LIBC_POLICY_H
#define LIBC_POLICY_H

#include "libc_registry.h"

#include <string>
#include <vector>

namespace n_libc {

	//Capability policy used by the interpretation layer.  A signature is allowed
	//only when every flag it requires is in allow_mask.  The safe default denies
	//filesystem access, process control, environment access and unsafe calls.
	struct ClibcPolicy
	{
		unsigned int allow_mask;

		ClibcPolicy() :allow_mask(default_allow_mask()) {}
		explicit ClibcPolicy(unsigned int mask) :allow_mask(mask) {}

		static unsigned int all_mask();
		static unsigned int dangerous_mask();
		static unsigned int default_allow_mask();
		static ClibcPolicy safe_default();
		static ClibcPolicy allow_all();

		bool allows(unsigned int flags) const;
		bool allows(const LibcSignature &sig) const;
		std::vector<std::string> denied_flags(unsigned int flags) const;
		std::string describe() const;

		//Update the mask from CLI/API names: "all", "fs-read", "fs-write",
		//"read", "write", "process", "env", "unsafe", "pure", "memory", ...
		bool enable_name(const std::string &name);
		bool disable_name(const std::string &name);
		static bool name_to_bit(const std::string &name, unsigned int &bit);
		static std::string bit_name(unsigned int bit);
	};

}

using namespace n_libc;

#endif
