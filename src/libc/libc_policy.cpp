#include "libc_policy.h"

#include <sstream>

namespace n_libc {

namespace {

struct FlagName
{
	const char *name;
	unsigned int bit;
};

static const FlagName kFlagNames[] = {
	{ "pure", libc_flag_pure },
	{ "memory", libc_flag_memory },
	{ "stdio", libc_flag_stdio },
	{ "fs-read", libc_flag_fs_read },
	{ "fs-write", libc_flag_fs_write },
	{ "process", libc_flag_process },
	{ "env", libc_flag_env },
	{ "time", libc_flag_time },
	{ "locale", libc_flag_locale },
	{ "stateful", libc_flag_stateful },
	{ "unsafe", libc_flag_unsafe },
	{ "variadic", libc_flag_variadic },
	{ "out", libc_flag_out },
	{ "resource", libc_flag_resource },
	{ "wide", libc_flag_wide },
	{ "deprecated", libc_flag_deprecated },
	{ "nondeterministic", libc_flag_nondeterministic },
	{ "io", libc_flag_io }
};

}

unsigned int ClibcPolicy::all_mask()
{
	unsigned int m = 0;

	for (size_t i = 0; i < sizeof(kFlagNames) / sizeof(kFlagNames[0]); ++i) m |= kFlagNames[i].bit;
	return m;
}

unsigned int ClibcPolicy::dangerous_mask()
{
	return libc_flag_fs_read | libc_flag_fs_write | libc_flag_process |
		libc_flag_env | libc_flag_unsafe;
}

unsigned int ClibcPolicy::default_allow_mask()
{
	return all_mask() & ~dangerous_mask();
}

ClibcPolicy ClibcPolicy::safe_default()
{
	return ClibcPolicy(default_allow_mask());
}

ClibcPolicy ClibcPolicy::allow_all()
{
	return ClibcPolicy(all_mask());
}

bool ClibcPolicy::allows(unsigned int flags) const
{
	return (flags & ~this->allow_mask) == 0;
}

bool ClibcPolicy::allows(const LibcSignature &sig) const
{
	return this->allows(sig.flags);
}

bool ClibcPolicy::name_to_bit(const std::string &name, unsigned int &bit)
{
	std::string n = name;

	for (size_t i = 0; i < n.size(); ++i)
	{
		if (n[i] == '_') n[i] = '-';
	}
	if (n == "read") n = "fs-read";
	else if (n == "write") n = "fs-write";
	else if (n == "file") n = "fs-write";
	else if (n == "files") n = "fs-write";
	else if (n == "all") { bit = ClibcPolicy::all_mask(); return true; }
	else if (n == "default" || n == "safe") { bit = ClibcPolicy::default_allow_mask(); return true; }
	for (size_t i = 0; i < sizeof(kFlagNames) / sizeof(kFlagNames[0]); ++i)
	{
		if (n == kFlagNames[i].name)
		{
			bit = kFlagNames[i].bit;
			return true;
		}
	}
	return false;
}

std::string ClibcPolicy::bit_name(unsigned int bit)
{
	for (size_t i = 0; i < sizeof(kFlagNames) / sizeof(kFlagNames[0]); ++i)
	{
		if (kFlagNames[i].bit == bit) return kFlagNames[i].name;
	}
	return "unknown";
}

bool ClibcPolicy::enable_name(const std::string &name)
{
	unsigned int bit = 0;

	if (!name_to_bit(name, bit)) return false;
	this->allow_mask |= bit;
	return true;
}

bool ClibcPolicy::disable_name(const std::string &name)
{
	unsigned int bit = 0;

	if (!name_to_bit(name, bit)) return false;
	this->allow_mask &= ~bit;
	return true;
}

std::vector<std::string> ClibcPolicy::denied_flags(unsigned int flags) const
{
	std::vector<std::string> out;

	for (size_t i = 0; i < sizeof(kFlagNames) / sizeof(kFlagNames[0]); ++i)
	{
		if ((flags & kFlagNames[i].bit) != 0 && (this->allow_mask & kFlagNames[i].bit) == 0)
			out.push_back(kFlagNames[i].name);
	}
	return out;
}

std::string ClibcPolicy::describe() const
{
	std::ostringstream os;
	bool first = true;

	os << "allow=";
	for (size_t i = 0; i < sizeof(kFlagNames) / sizeof(kFlagNames[0]); ++i)
	{
		if ((this->allow_mask & kFlagNames[i].bit) == 0) continue;
		if (!first) os << ",";
		os << kFlagNames[i].name;
		first = false;
	}
	return os.str();
}

}
